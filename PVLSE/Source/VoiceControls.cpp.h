namespace voiceControls {
static std::string normalized(const String& text) {
    auto tokens=pvlseVoice::words::tokenize(text.toStdString());
    return pvlseVoice::words::join(tokens,0,tokens.size());
}

static bool named(const String& label,const std::string& query) {
    if(label.isEmpty() || query.empty())return false;
    if(normalized(label)==query)return true;
    // PVLSE menu captions append a keyboard shortcut after a run of spaces.
    const auto tab=label.indexOfChar('\t');
    const auto gap=label.indexOf("  ");
    const auto end=tab<0?gap:gap<0?tab:std::min(tab,gap);
    return end>0 && normalized(label.substring(0,end))==query;
}

struct Query { bool option; std::string target, box; };
static std::optional<Query> parse(const String& phrase,bool en) {
    using namespace pvlseVoice::words;
    auto text=pvlseVoice::words::polite(normalized(phrase),en?pvlseVoice::Language::english:pvlseVoice::Language::spanish);
    const bool option=en?stripStart(text,{"select the option","choose the option","select option","choose option"})
                        :stripStart(text,{"selecciona la opcion","elige la opcion","selecciona opcion","elige opcion"});
    if(!option) {
        const bool press=en?stripStart(text,{"click on","click","press"})
                           :stripStart(text,{"haz clic en","haz click en","pulsa","presiona"});
        if(!press)return {};
        if(en)stripStart(text,{"the button","button"});
        else stripStart(text,{"el boton","boton"});
    }
    Query query{option,text,{}};
    if(option) {
        const std::string separator=en?" in ":" en ";
        const auto pos=text.rfind(separator);
        if(pos!=std::string::npos) {
            query.target=text.substr(0,pos);
            query.box=text.substr(pos+separator.size());
            if(query.box.empty())query.target.clear();
        }
    }
    return query;
}

struct Candidate {
    Component::SafePointer<Component> component;
    enum Action { button, combo, choose, menuPress, submenu } action;
    int item=0;
};
static void collect(Component& c,Component& root,Rectangle<int> shown,const Query& query,std::vector<Candidate>& matches) {
    if(!c.isEnabled() || matches.size()>1)return;
    if(auto* box=dynamic_cast<ComboBox*>(&c)) {
        auto accepts=[&](const std::string& name){
            return named(box->getTitle(),name)||named(box->getName(),name)||named(box->getText(),name);
        };
        if(query.option && (query.box.empty()||accepts(query.box))) {
            for(int i=0;i<box->getNumItems();++i) {
                const int item=box->getItemId(i);
                if(item>0&&box->isItemEnabled(item)&&named(box->getItemText(i),query.target))
                    matches.push_back({box,Candidate::choose,item});
            }
        } else if(!query.option && accepts(query.target))matches.push_back({box,Candidate::combo});
        return;
    }
    if(auto* b=dynamic_cast<Button*>(&c)) {
        if(!query.option&&(named(b->getButtonText(),query.target)||named(b->getTitle(),query.target)||
           (b->getButtonText().isEmpty()&&named(b->getName(),query.target))))matches.push_back({b,Candidate::button});
        return;
    }
    // Only inspect accessibility names for actual menus, avoiding thousands of
    // accessibility peers on a normal Arrangement button search.
    if(root.isCurrentlyModal() && query.box.empty()) {
        auto* a=c.getAccessibilityHandler();
        if(a&&a->getRole()==AccessibilityRole::menuItem&&named(a->getTitle(),query.target)) {
            const auto& acts=a->getActions();
            if(acts.contains(AccessibilityActionType::press))matches.push_back({&c,Candidate::menuPress});
            else if(acts.contains(AccessibilityActionType::showMenu))matches.push_back({&c,Candidate::submenu});
            return;
        }
    }
    for(auto* child:c.getChildren()) {
        if(!child->isVisible())continue;
        auto visible=shown.getIntersection(root.getLocalArea(child,child->getLocalBounds()));
        if(!visible.isEmpty())collect(*child,root,visible,query,matches);
        if(matches.size()>1)break;
    }
}

static bool invoke(const Candidate& target) {
    auto* c=target.component.getComponent();
    if(!c||!c->isEnabled())return false;
    switch(target.action) {
        case Candidate::button: static_cast<Button*>(c)->triggerClick();return true;
        case Candidate::combo: static_cast<ComboBox*>(c)->showPopup();return true;
        case Candidate::choose: static_cast<ComboBox*>(c)->setSelectedId(target.item,sendNotificationSync);return true;
        default: {
            auto* a=c->getAccessibilityHandler();
            return a&&a->getActions().invoke(target.action==Candidate::menuPress?AccessibilityActionType::press:AccessibilityActionType::showMenu);
        }
    }
}
}
std::optional<bool> Main::tryVoiceControl(const String& phrase) {
    const bool en=voiceEnglish();
    auto query=voiceControls::parse(phrase,en);
    if(!query)return {};
    Component* scope=Component::getCurrentlyModalComponent();
    if(!scope) {
        scope=this;
        auto* active=TopLevelWindow::getActiveTopLevelWindow();
        for(auto* win:windows)if(active==win){scope=win;break;}
    }
    std::vector<voiceControls::Candidate> candidates;
    voiceControls::collect(*scope,*scope,scope->getLocalBounds(),*query,candidates);
    if(candidates.size()==1)return voiceControls::invoke(candidates.front());
    if(candidates.empty())setStatus(en?"No available control matches that name in this window.":String::fromUTF8("Ningún control disponible en esta ventana tiene ese nombre."));
    else setStatus(en?"More than one control matches that name.":"Varios controles coinciden con ese nombre.");
    return false;
}
