// PEERK DOOM // VST3 launcher / native game viewport (Windows only)
// This plug-in does not contain or modify Doom game data or the Doom engine.
// GZDoom is launched as a child process and its native window is hosted via JUCE.



#if JUCE_WINDOWS
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
#endif

#include <vector>

namespace
{
    const auto ink       = juce::Colour (0xff0d0f10);
    const auto surface   = juce::Colour (0xff171b1c);
    const auto line      = juce::Colour (0xff434b4e);
    const auto white     = juce::Colour (0xffecede7);
    const auto grey      = juce::Colour (0xff97a1a0);
    const auto accent    = juce::Colour (0xffd8f032);
    const auto warning   = juce::Colour (0xffe47b59);

   #if JUCE_WINDOWS
    struct SearchWindowState
    {
        DWORD processId{};
        HWND result{};
    };

    BOOL CALLBACK windowSearchProc (HWND hwnd, LPARAM param)
    {
        auto& state = *reinterpret_cast<SearchWindowState*> (param);
        DWORD candidateId = 0;
        GetWindowThreadProcessId (hwnd, &candidateId);

        if (candidateId != state.processId || ! IsWindowVisible (hwnd)
            || GetWindow (hwnd, GW_OWNER) != nullptr)
            return TRUE;

        // Choose the main top-level native game window, not a hidden helper.
        RECT rect{};
        if (! GetWindowRect (hwnd, &rect) || rect.right - rect.left < 320
            || rect.bottom - rect.top < 200)
            return TRUE;

        state.result = hwnd;
        return FALSE;
    }
   #endif
}

class PeerkDoomProcessor final : public juce::AudioProcessor
{
public:
    PeerkDoomProcessor()
        : juce::AudioProcessor (BusesProperties()
            .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
            .withOutput ("Output", juce::AudioChannelSet::stereo(), true)) {}

    const juce::String getName() const override { return "PEERK DOOM"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    bool isBusesLayoutSupported (const BusesLayout& layout) const override
    {
        return layout.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
            && layout.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
    }

    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override
    {
        // Deliberate dry passthrough. Game audio is played by GZDoom through Windows.
    }

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;

    void getStateInformation (juce::MemoryBlock& data) override
    {
        juce::XmlElement state ("PEERK_DOOM");
        state.setAttribute ("engine", enginePath);
        state.setAttribute ("wad", wadPath);
        state.setAttribute ("embed", embedByDefault);
        copyXmlToBinary (state, data);
    }

    void setStateInformation (const void* data, int size) override
    {
        if (auto state = getXmlFromBinary (data, size))
        {
            if (state->hasTagName ("PEERK_DOOM"))
            {
                enginePath = state->getStringAttribute ("engine");
                wadPath = state->getStringAttribute ("wad");
                embedByDefault = state->getBoolAttribute ("embed", true);
            }
        }
    }

    juce::String enginePath, wadPath;
    bool embedByDefault = true;
};

class PeerkDoomEditor final : public juce::AudioProcessorEditor,
                              private juce::Timer
{
public:
    explicit PeerkDoomEditor (PeerkDoomProcessor& processor)
        : AudioProcessorEditor (&processor), proc (processor)
    {
        setSize (1120, 860);
        setOpaque (true);
        setWantsKeyboardFocus (true);

        configureButton (selectEngine, "01  MOTOR // EXE", [this] { chooseFile (true); });
        configureButton (selectWad, "02  JUEGO // WAD", [this] { chooseFile (false); });
        configureButton (launch, "INICIAR JUEGO", [this] { startGame(); }, true);
        configureButton (stop, "DETENER", [this] { stopGame(); });
        configureButton (toggleDock, "VENTANA EXTERNA", [this] { toggleEmbedding(); });
        configureButton (focusGame, "ACTIVAR MANDO / TECLADO", [this] { focusGameWindow(); });

        for (auto* lbl : { &engineInfo, &wadInfo, &status })
        {
            lbl->setColour (juce::Label::textColourId, grey);
            lbl->setColour (juce::Label::backgroundColourId, surface);
            lbl->setFont (juce::Font(13.0f));
            lbl->setJustificationType (juce::Justification::centredLeft);
            addAndMakeVisible (*lbl);
        }

        setFileLabels();
        setStatus ("READY  /  SELECCIONA GZDOOM.EXE Y UN ARCHIVO IWAD .WAD");
        addAndMakeVisible (gameViewport);
        gameViewport.setVisible (false);
        embedded = proc.embedByDefault;
        toggleDock.setButtonText (embedded ? "VENTANA EXTERNA" : "INCRUSTAR JUEGO");
        stop.setEnabled (false);
        focusGame.setEnabled (false);
        startTimerHz (10);
    }

    ~PeerkDoomEditor() override
    {
        stopTimer();
        stopGame();
        activeChooser.reset();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (ink);
        g.setColour (accent);
        g.fillRect (24, 22, 9, 55);
        g.setFont (juce::Font(39.0f, juce::Font::bold));
        g.drawText ("PEERK  /  DOOM", 48, 21, 690, 46, juce::Justification::centredLeft);
        g.setColour (grey);
        g.setFont (juce::Font(12.0f));
        g.drawText ("VIDEO GAME SYSTEM  /  VST3  /  WIN64  /  UNIT 001", 52, 69, 730, 18,
                    juce::Justification::centredLeft);

        g.setColour (line);
        g.drawHorizontalLine (100.0f, 24.0f, (float) getWidth() - 24.0f);
        g.drawHorizontalLine (221.0f, 24.0f, (float) getWidth() - 24.0f);

        // DOS-style diagnostic grid and placeholder; HWNDComponent overlays it when docked.
        const auto view = getGameArea();
        g.setColour (surface);
        g.fillRect (view);
        g.setColour (juce::Colour (0xff282e30));
        for (int x = view.getX(); x < view.getRight(); x += 32)
            g.drawVerticalLine (x, (float) view.getY(), (float) view.getBottom());
        for (int y = view.getY(); y < view.getBottom(); y += 32)
            g.drawHorizontalLine ((float) y, (float) view.getX(), (float) view.getRight());
        g.setColour (accent);
        g.drawRect (view, 1);

        if (gameWindow == nullptr || ! embedded)
        {
            g.setColour (white);
            g.setFont (juce::Font(35.0f, juce::Font::bold));
            g.drawText (gameWindow == nullptr ? "NO GAME SIGNAL" : "GAME IN EXTERNAL WINDOW",
                        view.reduced (24).withHeight (80), juce::Justification::centred);
            g.setColour (grey);
            g.setFont (juce::Font(14.0f));
            g.drawText ("GZDOOM ENGINE / XINPUT + DIRECTINPUT / EXTERNAL AUDIO",
                        view.reduced (24).withTrimmedTop (86).withHeight (30), juce::Justification::centred);
        }

        g.setColour (line);
        g.drawHorizontalLine ((float) getHeight() - 53.0f, 24.0f, (float) getWidth() - 24.0f);
        g.setColour (grey);
        g.setFont (juce::Font(11.0f));
        g.drawText ("CONTROL  /  XBOX XINPUT  /  GENERIC PC DIRECTINPUT  /  CONFIGURAR EN OPCIONES DE GZDOOM",
                    24, getHeight() - 44, getWidth() - 48, 18, juce::Justification::centredLeft);
        g.drawText ("ENGINE AUDIO IS NOT ROUTED INTO DAW", 24, getHeight() - 25,
                    getWidth() - 48, 18, juce::Justification::centredRight);
    }

    void resized() override
    {
        const int w = getWidth();
        selectEngine.setBounds (24, 116, 190, 40);
        engineInfo.setBounds  (224, 116, w / 2 - 246, 40);
        selectWad.setBounds   (w / 2 + 12, 116, 182, 40);
        wadInfo.setBounds    (w / 2 + 204, 116, w / 2 - 228, 40);

        launch.setBounds     (24, 172, 197, 36);
        stop.setBounds       (231, 172, 130, 36);
        toggleDock.setBounds (371, 172, 190, 36);
        focusGame.setBounds  (571, 172, 252, 36);
        status.setBounds     (833, 172, w - 857, 36);

        const auto area = getGameArea();
        gameViewport.setBounds (area.reduced (1));
       #if JUCE_WINDOWS
        if (gameWindow != nullptr && embedded)
            gameViewport.updateHWNDBounds();
       #endif
    }

private:
    juce::Rectangle<int> getGameArea() const
    {
        return { 24, 234, getWidth() - 48, getHeight() - 306 };
    }

    void configureButton (juce::TextButton& button, const juce::String& caption,
                          std::function<void()> callback, bool important = false)
    {
        button.setButtonText (caption);
        button.setColour (juce::TextButton::buttonColourId, important ? accent : surface);
        button.setColour (juce::TextButton::buttonOnColourId, accent);
        button.setColour (juce::TextButton::textColourOffId, important ? ink : white);
        button.setColour (juce::TextButton::textColourOnId, ink);
        button.onClick = std::move (callback);
        addAndMakeVisible (button);
    }

    void setStatus (const juce::String& message)
    {
        status.setText (message, juce::dontSendNotification);
    }

    void setFileLabels()
    {
        engineInfo.setText (proc.enginePath.isEmpty() ? "SIN MOTOR" : proc.enginePath,
                            juce::dontSendNotification);
        wadInfo.setText (proc.wadPath.isEmpty() ? "SIN WAD" : proc.wadPath,
                         juce::dontSendNotification);
        engineInfo.setTooltip (proc.enginePath);
        wadInfo.setTooltip (proc.wadPath);
    }

    void chooseFile (bool engine)
    {
        activeChooser = std::make_unique<juce::FileChooser> (
            engine ? "Selecciona gzdoom.exe" : "Selecciona DOOM.WAD / DOOM2.WAD / freedoom2.wad",
            juce::File::getSpecialLocation (juce::File::userHomeDirectory),
            engine ? "*.exe" : "*.wad");

        juce::Component::SafePointer<PeerkDoomEditor> weak (this);
        activeChooser->launchAsync (juce::FileBrowserComponent::openMode
                                   | juce::FileBrowserComponent::canSelectFiles,
                                   [weak, engine] (const juce::FileChooser& chooser)
        {
            if (weak == nullptr)
                return;
            auto selected = chooser.getResult();
            if (selected.existsAsFile())
            {
                if (engine) weak->proc.enginePath = selected.getFullPathName();
                else        weak->proc.wadPath = selected.getFullPathName();
                weak->setFileLabels();
                weak->setStatus ("CONFIGURACION ACTUALIZADA");
            }
        });
    }

    void startGame()
    {
       #if JUCE_WINDOWS
        if (processInfo.hProcess != nullptr)
            return;

        const juce::File exe (proc.enginePath), wad (proc.wadPath);
        if (! exe.existsAsFile() || ! exe.hasFileExtension ("exe") || ! wad.existsAsFile()
            || ! wad.hasFileExtension ("wad"))
        {
            setStatus ("FALTA EXE / WAD");
            return;
        }

        const juce::String exeName = exe.getFileName();
        if (! exeName.equalsIgnoreCase ("gzdoom.exe"))
        {
            setStatus ("SE NECESITA GZDOOM.EXE");
            return;
        }

        const juce::String command = "\"" + exe.getFullPathName() + "\" -iwad \""
                                   + wad.getFullPathName()
                                   + "\" -window -width 1024 -height 576 +fullscreen 0";
        std::wstring mutableCommand (command.toWideCharPointer());
        std::vector<wchar_t> commandLine (mutableCommand.begin(), mutableCommand.end());
        commandLine.push_back (L'\0');
        juce::String exePath (exe.getFullPathName());
        juce::String workingFolder (exe.getParentDirectory().getFullPathName());
        STARTUPINFOW startup{};
        startup.cb = sizeof (startup);
        PROCESS_INFORMATION spawned{};

        const BOOL ok = CreateProcessW (exePath.toWideCharPointer(), commandLine.data(),
                                        nullptr, nullptr, FALSE, 0, nullptr,
                                        workingFolder.toWideCharPointer(), &startup, &spawned);
        if (! ok)
        {
            setStatus ("ERROR WIN32 #" + juce::String ((int) GetLastError()));
            return;
        }
        processInfo = spawned;
        CloseHandle (processInfo.hThread);
        processInfo.hThread = nullptr;
        gameWindow = nullptr;
        originalStyle = 0;
        gameViewport.setVisible (false);
        launch.setEnabled (false);
        stop.setEnabled (true);
        setStatus ("INICIANDO GZDOOM...");
       #else
        setStatus ("WINDOWS ONLY");
       #endif
    }

    void stopGame()
    {
       #if JUCE_WINDOWS
        if (processInfo.hProcess == nullptr)
            return;

        if (gameWindow != nullptr && IsWindow (gameWindow))
            PostMessageW (gameWindow, WM_CLOSE, 0, 0);

        // A cooperative shutdown gives GZDoom a chance to save its configuration.
        const auto result = WaitForSingleObject (processInfo.hProcess, 1000);
        if (result == WAIT_TIMEOUT)
        {
            TerminateProcess (processInfo.hProcess, 0);
            WaitForSingleObject (processInfo.hProcess, 200);
        }

        gameViewport.setHWND (nullptr);
        gameViewport.setVisible (false);
        CloseHandle (processInfo.hProcess);
        processInfo = {};
        gameWindow = nullptr;
        originalStyle = 0;
        launch.setEnabled (true);
        stop.setEnabled (false);
        focusGame.setEnabled (false);
        setStatus ("STOP / ENGINE OFFLINE");
        repaint();
       #endif
    }

    void embedGameWindow()
    {
       #if JUCE_WINDOWS
        if (gameWindow == nullptr || ! IsWindow (gameWindow))
            return;

        if (originalStyle == 0)
            originalStyle = GetWindowLongPtrW (gameWindow, GWL_STYLE);

        const LONG_PTR style = (originalStyle & ~(WS_POPUP | WS_CAPTION | WS_THICKFRAME
                         | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX)) | WS_CHILD | WS_VISIBLE;
        SetWindowLongPtrW (gameWindow, GWL_STYLE, style);
        gameViewport.setHWND (gameWindow);
        gameViewport.setVisible (true);
        gameViewport.updateHWNDBounds();
        SetWindowPos (gameWindow, nullptr, 0, 0, getGameArea().getWidth() - 2,
                      getGameArea().getHeight() - 2,
                      SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
        setStatus ("GAME / EMBEDDED");
        repaint();
       #endif
    }

    void detachGameWindow()
    {
       #if JUCE_WINDOWS
        if (gameWindow == nullptr || ! IsWindow (gameWindow))
            return;
        gameViewport.setHWND (nullptr);
        gameViewport.setVisible (false);
        SetParent (gameWindow, nullptr);
        if (originalStyle != 0)
            SetWindowLongPtrW (gameWindow, GWL_STYLE, originalStyle);
        SetWindowPos (gameWindow, HWND_TOP, 100, 100, 1024, 576,
                      SWP_SHOWWINDOW | SWP_FRAMECHANGED);
        ShowWindow (gameWindow, SW_SHOW);
        setStatus ("GAME / EXTERNAL");
        repaint();
       #endif
    }

    void toggleEmbedding()
    {
        embedded = ! embedded;
        proc.embedByDefault = embedded;
        toggleDock.setButtonText (embedded ? "VENTANA EXTERNA" : "INCRUSTAR JUEGO");
        if (gameWindow != nullptr)
        {
            if (embedded) embedGameWindow();
            else          detachGameWindow();
        }
        repaint();
    }

    void focusGameWindow()
    {
       #if JUCE_WINDOWS
        if (gameWindow != nullptr && IsWindow (gameWindow))
        {
            SetForegroundWindow (embedded ? (HWND) getWindowHandle() : gameWindow);
            SetFocus (gameWindow);
            setStatus ("INPUT / GAME ACTIVE");
        }
       #endif
    }

    void timerCallback() override
    {
       #if JUCE_WINDOWS
        if (processInfo.hProcess == nullptr)
            return;

        if (WaitForSingleObject (processInfo.hProcess, 0) == WAIT_OBJECT_0)
        {
            gameViewport.setHWND (nullptr);
            gameViewport.setVisible (false);
            CloseHandle (processInfo.hProcess);
            processInfo = {};
            gameWindow = nullptr;
            originalStyle = 0;
            launch.setEnabled (true);
            stop.setEnabled (false);
            focusGame.setEnabled (false);
            setStatus ("ENGINE / TERMINATED");
            repaint();
            return;
        }

        if (gameWindow == nullptr)
        {
            SearchWindowState state { processInfo.dwProcessId, nullptr };
            EnumWindows (windowSearchProc, reinterpret_cast<LPARAM> (&state));
            if (state.result != nullptr)
            {
                gameWindow = state.result;
                originalStyle = GetWindowLongPtrW (gameWindow, GWL_STYLE);
                focusGame.setEnabled (true);
                if (embedded) embedGameWindow();
                else          setStatus ("GAME / EXTERNAL");
                repaint();
            }
        }
       #endif
    }

    PeerkDoomProcessor& proc;
    juce::TextButton selectEngine, selectWad, launch, stop, toggleDock, focusGame;
    juce::Label engineInfo, wadInfo, status;
    #if JUCE_WINDOWS
    juce::HWNDComponent gameViewport;
#else
    juce::Component gameViewport;
#endif
    std::unique_ptr<juce::FileChooser> activeChooser;
    bool embedded = true;

   #if JUCE_WINDOWS
    PROCESS_INFORMATION processInfo{};
    HWND gameWindow = nullptr;
    LONG_PTR originalStyle = 0;
   #else
    void* gameWindow = nullptr;
   #endif

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PeerkDoomEditor)
};

juce::AudioProcessorEditor* PeerkDoomProcessor::createEditor()
{
    return new PeerkDoomEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PeerkDoomProcessor();
}
