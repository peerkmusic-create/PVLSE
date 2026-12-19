#include "Editor.h"
using namespace juce;
namespace
{
const Colour canvas{0xff151718}, tile{0xff222526}, ink{0xffeeeae0}, muted{0xffb4b3a9}, line{0xff424646}, accent{0xffff5b3f};
const char *sections[] = {"CUERPO", "GOLPE", "BORDONERA", "SALIDA"};
const char *shortNames[] = {"Afinación", "Nivel", "Cola", "Resonancia", "Caída tonal", "Nivel", "Duración", "Brillo", "Aro", "Vel. MIDI", "Nivel", "Cola", "Brillo", "Tensión", "Anchura", "Paso alto", "Presencia", "Saturación", "Var. MIDI", "Salida"};
const char *hints[] = {"Frecuencia del modo fundamental del parche.", "Nivel del parche afinado.", "Tiempo de caída del cuerpo hasta -60 dB.", "Mezcla de modos inarmónicos del parche.", "Barrido inicial de afinación en semitonos.", "Nivel del ataque de baqueta y aro.", "Duración del ataque de baqueta.", "Frecuencia superior del ruido del golpe.", "Mezcla de resonancia del aro en el golpe.", "Respuesta de nivel y timbre a la velocidad MIDI.", "Nivel de los bordones.", "Tiempo de caída del ruido hasta -60 dB.", "Frecuencia superior del ruido de bordones.", "Modifica el filtro y el ataque de los bordones.", "Abre sólo la bordonera en estéreo.", "Frecuencia de corte del filtro de salida.", "Ganancia en la zona de presencia.", "Cantidad de saturación.", "Variación de timbre y afinación entre golpes MIDI.", "Nivel de salida."};
String utf(const char *s)
{
    return String::fromUTF8(s);
}
void type(Graphics &g, String s, Rectangle<int> r, float h, Colour c, bool bold = false, Justification j = Justification::centredLeft)
{
    g.setColour(c);
    g.setFont(Font(h, bold ? Font::bold : Font::plain));
    g.drawText(s, r, j, true);
}
String pitchName(float freq)
{
    const int midi = roundToInt(69 + 12 * std::log2(freq / 440.f));
    const char *names[] = {"Do", "Do#", "Re", "Re#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si"};
    const int cents = roundToInt(1200 * std::log2(freq / (440 * std::pow(2., (midi - 69) / 12.))));
    return String(names[midi % 12]) + String(midi / 12 - 1) + (cents >= 0 ? " +" : " ") + String(cents) + " ct";
}
}
SnareSkin::SnareSkin()
{
    setColour(TextButton::buttonColourId, Colour(0xff343838));
    setColour(TextButton::textColourOffId, ink);
    setColour(ComboBox::backgroundColourId, tile);
    setColour(ComboBox::outlineColourId, line);
    setColour(ComboBox::textColourId, ink);
    setColour(PopupMenu::backgroundColourId, tile);
    setColour(PopupMenu::textColourId, ink);
    setColour(Slider::textBoxTextColourId, ink);
    setColour(Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour(Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour(Slider::textBoxHighlightColourId, accent.darker(.5f));
}
void SnareSkin::drawButtonBackground(Graphics &g, Button &, const Colour &colour, bool hot, bool down)
{
    g.setColour(down ? colour.darker(.22f) : hot ? colour.brighter(.12f) : colour);
    g.fillAll();
}
void SnareSkin::drawRotarySlider(Graphics &g, int x, int y, int w, int h, float v, float a, float b, Slider &)
{
    auto r = Rectangle<float>(float(x), float(y), float(w), float(h)).reduced(5);
    float rad = std::min(r.getWidth(), r.getHeight()) * .5f;
    auto c = r.getCentre();
    float theta = a + (b - a) * v;
    Path arc;
    arc.addCentredArc(c.x, c.y, rad, rad, 0, a, b, true);
    g.setColour(line);
    g.strokePath(arc, PathStrokeType(2.5f));
    if (v > 0)
    {
        Path on;
        on.addCentredArc(c.x, c.y, rad, rad, 0, a, theta, true);
        g.setColour(accent);
        g.strokePath(on, PathStrokeType(2.5f));
    }
    float ri = std::max(2.f, rad - 4);
    g.setColour(canvas);
    g.fillEllipse(c.x - ri, c.y - ri, 2 * ri, 2 * ri);
    g.setColour(ink);
    g.drawLine(c.x + std::sin(theta)*ri * .40f, c.y - std::cos(theta)*ri * .40f, c.x + std::sin(theta)*ri * .90f, c.y - std::cos(theta)*ri * .90f, 2);
}
SnareEditor::SnareEditor(SnareProcessor &p): AudioProcessorEditor(p), processor(p)
{
    setLookAndFeel(&skin);
    setOpaque(true);
    for (int i = 0; i < processor.getNumPrograms(); ++i)
        presets.addItem(processor.getProgramName(i), i + 1);
    presets.setSelectedId(p.getCurrentProgram() + 1, dontSendNotification);
    presets.setTooltip("Banco de fábrica");
    presets.onChange = [this] {choosePreset(presets.getSelectedId() - 1);};
    addAndMakeVisible(presets);
    for (auto *b :
            {
                &previous, &next, &hit, &wave, &variation, &open, &save
            })
        addAndMakeVisible(b);
    hit.setColour(TextButton::buttonColourId, accent);
    hit.setColour(TextButton::textColourOffId, canvas);
    previous.onClick = [this] {choosePreset((processor.getCurrentProgram() + processor.getNumPrograms() - 1) % processor.getNumPrograms());};
    next.onClick = [this] {choosePreset((processor.getCurrentProgram() + 1) % processor.getNumPrograms());};
    hit.onClick = [this] {processor.pendingAudition.store(1);};
    wave.onClick = [this] {fileAction(FileAction::wav);};
    save.onClick = [this] {fileAction(FileAction::save);};
    open.onClick = [this] {fileAction(FileAction::load);};
    variation.setTooltip(utf("Varía las tres capas y conserva la afinación base y el procesado de salida."));
    variation.onClick = [this] {processor.vary(); processor.pendingAudition.store(1); message(utf("Variación aplicada"));};
    for (int i = 0; i < snare::Count; ++i)
    {
        auto &slider = sliders[size_t(i)];
        auto s = snare::specs[i];
        slider.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle(Slider::TextBoxBelow, false, 74, 19);
        slider.setDoubleClickReturnValue(true, s.def);
        slider.setTooltip(utf(hints[i]));
        slider.setName(utf(s.name));
        slider.setNumDecimalPlacesToDisplay(s.step < 1 ? 1 : 0);
        addAndMakeVisible(slider);
        attachments[i] = std::make_unique<SnareProcessor::State::SliderAttachment>(processor.state, s.id, slider);
        slider.textFromValueFunction = [s](double v)
        {
            return String(v, s.step < 1 ? 1 : 0) + " " + s.unit;
        };
        slider.valueFromTextFunction = [](const String & txt)
        {
            return txt.replaceCharacter(',', '.').getDoubleValue();
        };
        slider.updateText();
    }
    setSize(944, 595);
    setResizable(true, true);
    setResizeLimits(805, 535, 1420, 890);
    plot();
    startTimerHz(10);
}
SnareEditor::~SnareEditor()
{
    stopTimer();
    chooser.reset();
    setLookAndFeel(nullptr);
}
void SnareEditor::choosePreset(int i)
{
    if (!isPositiveAndBelow(i, processor.getNumPrograms()))
        return;
    processor.setCurrentProgram(i);
    presets.setSelectedId(i + 1, dontSendNotification);
    processor.pendingAudition.store(1);
    message({});
}
void SnareEditor::message(const String &s)
{
    status = s;
    repaint();
}
void SnareEditor::resized()
{
    const int w = getWidth(), h = getHeight(), pad = 18;
    hit.setBounds(w - 267, 17, 102, 34);
    wave.setBounds(w - 157, 17, 139, 34);
    int y = 78;
    previous.setBounds(pad, y, 32, 28);
    presets.setBounds(pad + 36, y, 204, 28);
    next.setBounds(pad + 244, y, 32, 28);
    variation.setBounds(pad + 286, y, 76, 28);
    save.setBounds(w - pad - 172, y, 82, 28);
    open.setBounds(w - pad - 82, y, 82, 28);
    scope = {pad, 120, w - 2 * pad, juce::jlimit(72, 128, h / 5 - 12)};
    const int top = scope.getBottom() + 14, foot = h - 31, gap = 10;
    int panelW = (w - 2 * pad - gap) / 2, panelH = (foot - top - gap) / 2;
    for (int k = 0; k < 4; ++k)
    {
        panels[k] = {pad + (k % 2) *(panelW + gap), top + (k / 2) *(panelH + gap), panelW, panelH};
        auto area = panels[k].reduced(8, 0);
        area.removeFromTop(29);
        area.removeFromBottom(6);
        for (int j = 0; j < 5; ++j)
        {
            int left = area.getX() + j * area.getWidth() / 5, right = area.getX() + (j + 1) * area.getWidth() / 5;
            sliders[k * 5 + j].setBounds(left, area.getY() + 17, right - left, area.getHeight() - 17);
        }
    }
}
void SnareEditor::plot()
{
    observed = processor.values();
    sampleRate = processor.getSampleRate();
    if (sampleRate < 8000)
        sampleRate = 48000;
    auto hitData = snare::render(observed, sampleRate);
    pos.fill(0);
    neg.fill(0);
    for (size_t i = 0; i < hitData.size(); ++i)
    {
        auto j = std::min(pos.size() - 1, i * pos.size() / hitData.size());
        const auto &f = hitData[i];
        pos[j] = std::max({pos[j], f[0], f[1]});
        neg[j] = std::min({neg[j], f[0], f[1]});
    }
    duration = roundToInt(1000.*double(hitData.size()) / sampleRate);
    plotted = true;
    repaint();
}
void SnareEditor::timerCallback()
{
    presets.setSelectedId(processor.getCurrentProgram() + 1, dontSendNotification);
    const auto sr = processor.getSampleRate();
    if ((processor.values() != observed || (sr >= 8000 && sr != sampleRate)) && !ModifierKeys::getCurrentModifiersRealtime().isAnyMouseButtonDown())
        plot();
}
void SnareEditor::paint(Graphics &g)
{
    const int w = getWidth(), h = getHeight();
    g.fillAll(canvas);
    g.setColour(ink);
    g.fillRect(0, 0, w, 64);
    g.setColour(accent);
    g.fillRect(0, 0, 8, 64);
    type(g, "PEERK", {19, 5, 102, 54}, 27, canvas, true);
    g.setColour(canvas);
    g.fillRect(118, 15, 2, 34);
    type(g, "SNARE ENGINE", {132, 4, w - 412, 55}, 32, canvas, true);
    if (status.isNotEmpty() && w > 870)
        type(g, status, {390, 77, w - 600, 29}, 12, muted);
    g.setColour(Colour(0xff0e1010));
    g.fillRect(scope);
    g.setColour(line);
    g.drawRect(scope);
    type(g, "FORMA DEL GOLPE", scope.withTrimmedLeft(10).withHeight(20), 12, muted, true);
    type(g, String(duration) + " ms", scope.withTrimmedRight(10).withHeight(20), 12, muted, false, Justification::centredRight);
    auto graph = scope.reduced(10, 5).withTrimmedTop(14);
    float y = graph.getCentreY(), amp = graph.getHeight() * .49f;
    g.setColour(Colour(0xff2f3434));
    for (int i = 0; i <= 8; ++i)
    {
        int x = graph.getX() + i * graph.getWidth() / 8;
        g.drawVerticalLine(x, float(graph.getY()), float(graph.getBottom()));
    }
    g.drawHorizontalLine(int(y), float(graph.getX()), float(graph.getRight()));
    if (plotted)
    {
        Path shape;
        for (size_t j = 0; j < pos.size(); ++j)
        {
            float x = graph.getX() + j * graph.getWidth() / float(pos.size() - 1);
            float yy = y - pos[j] * amp;
            if (j == 0)
                shape.startNewSubPath(x, yy);
            else
                shape.lineTo(x, yy);
        }
        for (int j = int(neg.size()) - 1; j >= 0; --j)
            shape.lineTo(graph.getX() + j * graph.getWidth() / float(neg.size() - 1), y - neg[j]*amp);
        shape.closeSubPath();
        g.setColour(accent);
        g.fillPath(shape);
    }
    for (int k = 0; k < 4; ++k)
    {
        auto p = panels[k];
        g.setColour(tile);
        g.fillRect(p);
        g.setColour(line);
        g.drawRect(p);
        g.setColour(accent);
        g.fillRect(p.getX(), p.getY(), 3, 26);
        type(g, sections[k], p.withTrimmedLeft(12).withHeight(27), 16, ink, true);
        if (k == 0)
            type(g, pitchName(float(sliders[snare::Tune].getValue())), p.withTrimmedRight(10).withHeight(27), 12, muted, false, Justification::centredRight);
        g.setColour(line);
        g.drawHorizontalLine(p.getY() + 27, float(p.getX()), float(p.getRight()));
        for (int j = 0; j < 5; ++j)
        {
            auto r = sliders[k * 5 + j].getBounds();
            type(g, utf(shortNames[k * 5 + j]), {r.getX(), r.getY() - 17, r.getWidth(), 18}, 13, ink, false, Justification::centred);
        }
    }
    type(g, "MIDI  /  ONE-SHOT", {18, h - 27, 180, 21}, 11, muted, true);
    type(g, String(roundToInt(sampleRate)) + " Hz   /   WAV 24 bit", {w - 263, h - 27, 245, 21}, 11, muted, false, Justification::centredRight);
}
void SnareEditor::fileAction(FileAction action)
{
    if (chooser)
        return;
    const bool loading = action == FileAction::load, wav = action == FileAction::wav;
    const String ext = wav ? ".wav" : ".psnare";
    auto initial = File::getSpecialLocation(File::userDocumentsDirectory);
    if (!loading)
        initial = initial.getChildFile(processor.getProgramName(processor.getCurrentProgram()) + ext);
    chooser = std::make_unique<FileChooser>(loading ? "Abrir preset" : wav ? "Exportar WAV" : "Guardar preset", initial, "*" + ext, true);
    auto snapshot = processor.values();
    int bank = processor.getCurrentProgram();
    int sr = roundToInt(processor.getSampleRate());
    if (sr < 8000)
        sr = 48000;
    chooser->launchAsync((loading ? FileBrowserComponent::openMode : FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting) | FileBrowserComponent::canSelectFiles,
                         [safe = Component::SafePointer<SnareEditor>(this), action, snapshot, bank, sr](const FileChooser & fc)
    {
        if (safe == nullptr)
            return;
        auto f = fc.getResult();
        if (f != File{})
            safe->runFile(action, f, snapshot, bank, sr);
        MessageManager::callAsync([safe] {if (safe != nullptr)safe->chooser.reset();});
    });
}
void SnareEditor::runFile(FileAction action, const File &f, const snare::Patch &p, int bank, int sr)
{
    if (action == FileAction::load)
    {
        if (f.getSize() > 128 * 1024)
        {
            message(utf("Preset no válido"));
            return;
        }
        auto xml = parseXML(f);
        if (xml && processor.restore(*xml, true))
        {
            message("Preset abierto");
            processor.pendingAudition.store(1);
        }
        else
            message(utf("Preset no válido"));
        return;
    }
    const bool wav = action == FileAction::wav;
    const File dest = f.getFileExtension().isEmpty() ? f.withFileExtension(wav ? "wav" : "psnare") : f;
    TemporaryFile temp(dest);
    bool ok = false;
    if (!wav)
    {
        auto xml = processor.encode(p, bank);
        ok = xml->writeTo(temp.getFile());
    }
    else
    {
        WavAudioFormat format;
        auto stream = temp.getFile().createOutputStream();
        if (stream && stream->openedOk())
        {
            std::unique_ptr<AudioFormatWriter> writer(format.createWriterFor(stream.get(), sr, 2, 24, {}, 0));
            if (writer)
            {
                stream.release();
                const auto sound = snare::render(p, sr);
                AudioBuffer<float> data(2, int(sound.size()));
                for (size_t i = 0; i < sound.size(); ++i)
                {
                    data.setSample(0, int(i), sound[i][0]);
                    data.setSample(1, int(i), sound[i][1]);
                }
                ok = writer->writeFromAudioSampleBuffer(data, 0, data.getNumSamples()) && writer->flush();
                writer.reset();
            }
        }
    }
    ok = ok && temp.overwriteTargetFileWithTemporary();
    message(ok ? (wav ? "WAV exportado" : "Preset guardado") : "Error al escribir el archivo");
}
