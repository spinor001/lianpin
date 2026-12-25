#include "lexicon.h"
#include <libime/pinyin/pinyindictionary.h>
#include <fcitx/addonfactory.h>
#include <fcitx/addonmanager.h>
#include <fcitx/inputmethodengine.h>
#include <fcitx/inputcontextmanager.h>
#include <fcitx/inputcontext.h>
#include <fcitx/inputpanel.h>
#include <fcitx/instance.h>
#include <fcitx/inputmethodmanager.h>
#include <fcitx/inputmethodgroup.h>
#include <fcitx/candidatelist.h>
#include <fcitx-utils/standardpath.h>
#include <fcitx-utils/event.h>
#include <fcitx-utils/log.h>
#include <filesystem>
#include <libime/pinyin/pinyinime.h>
#include <libime/pinyin/pinyincontext.h>
#include <libime/core/prediction.h>
#include <map>
#include <algorithm>
#include <functional>
#include <chrono>
#include <optional>
#include <unordered_set>
using namespace fcitx;
using namespace libime;
using Words = std::vector<std::string>;

struct Composition : InputContextProperty {
    explicit Composition(PinyinIME *ime): py(ime) {}
    PinyinContext py;
    fcitx::InputBuffer literal{InputBufferOption::AsciiOnly};
    Words hints;
    std::string prefix, previous;
    using Clock = std::chrono::steady_clock;
    Clock::time_point last{};
    std::string context() const {
        return Clock::now() - last < std::chrono::seconds(30) ? previous : std::string{};
    }
    void remember(std::string word) {
        previous = std::move(word);
        last = Clock::now();
    }
    std::weak_ptr<CandidateList> englishList;
    bool empty() const { return py.empty() && literal.empty(); }
    const std::string &raw() const {
        return literal.empty() ? py.userInput() : literal.userInput();
    }
    std::string verbatim() const {
        return py.selectedSentence() + raw().substr(py.selectedLength());
    }
    void clear() { previous.clear(); py.clear(); literal.clear(); hints.clear(); }
    void type(char ch) {
        hints.clear();
        if (literal.empty() && ((ch >= 'a' && ch <= 'z') || ch == '\'')) {
            py.type(uint32_t(ch));
            return;
        }
        if (literal.empty()) {
            literal.type(py.userInput());
            literal.setCursor(py.cursor());
            py.clear();
        }
        literal.type(uint32_t(ch));
    }
    void backspace() {
        if (literal.empty()) {
            if (py.cursor() > py.selectedLength()) py.backspace();
            else if (py.selectedLength()) py.cancel();
            return;
        }
        literal.backspace();
        // Editing ros2 back to ros should restore the regular pinyin candidates.
        if (!literal.empty() && literal.userInput().find_first_not_of("abcdefghijklmnopqrstuvwxyz'") == std::string::npos) {
            py.type(literal.userInput());
            py.setCursor(literal.cursor());
            literal.clear();
        }
    }
};

class Choice : public CandidateWord {
    std::function<void(InputContext*)> action;
public:
    Choice(std::string word, std::function<void(InputContext*)> f)
        : CandidateWord(Text(word)), action(std::move(f)) {}
    void select(InputContext *ic) const override {
        auto run = action; // Redrawing the panel may release this candidate.
        run(ic);
    }
};

class Lianpin : public InputMethodEngine {
    PinyinIME ime{std::make_unique<PinyinDictionary>(),
                  std::make_unique<UserLanguageModel>("/usr/lib/x86_64-linux-gnu/libime/zh_CN.lm")};
    Prediction next;
    std::unique_ptr<lianpin::Lexicon> lexicon;
    std::unique_ptr<EventSourceTime> saveTimer;
    FactoryFor<Composition> states{[this](InputContext &){return new Composition(&ime);}};
    void scheduleSave() {
        if (!saveTimer->isEnabled()) {
            saveTimer->setNextInterval(1500000);
            saveTimer->setOneShot();
        }
    }
    void finishEnglish(Composition &s, const std::string &word) {
        s.remember(lexicon->learnEnglish(word, s.context()));
        if (!s.previous.empty()) scheduleSave();
    }
    Words predict(const Words &words, const std::string &text) {
        static const std::map<std::string, Words> common{
            {"你好",{"世界","吗","朋友","呀"}},{"中国",{"人民","银行","移动","科学院"}},
            {"今天",{"天气","下午","晚上","的"}},{"明天",{"上午","见","下午"}},
            {"谢谢",{"你","大家","支持"}},{"我们",{"一起","可以","的"}},
            {"机器人",{"控制","仿真","开发","系统"}},{"系统",{"设置","配置","更新"}},
            {"输入法",{"切换","设置","联想"}},{"人工",{"智能","服务"}},
            {"测试",{"结果","报告","通过"}},{"北京",{"大学","市","时间"}},
            {"天气",{"不错","预报","很好"}},{"晚上",{"好","见"}}};
        Words out = lexicon->predictions(text);
        if (auto it=common.find(text);it!=common.end())
            for (const auto &word : it->second)
                if (out.size()<7 && std::find(out.begin(),out.end(),word)==out.end())
                    out.push_back(word);
        if (out.size()==7) return out;
        for(auto &s: next.predict(words, 32)) {
            // Prefer words over punctuation supplied by the statistical model.
            if(!s.empty() && s!=text && static_cast<unsigned char>(s[0])>=0xe4 &&
               static_cast<unsigned char>(s[0])<=0xe9 &&
               std::find(out.begin(),out.end(),s)==out.end()) out.push_back(s);
            if(out.size()==7) break;
        }
        return out;
    }
    static bool sensitive(InputContext *ic) {
        return ic->capabilityFlags().testAny(CapabilityFlag::PasswordOrSensitive);
    }

    // All candidate paths use the displayed order, including mouse selection
    // and punctuation. A native candidate can complete just part of the input.
    void commit(InputContext *ic, const std::string &text, const Words &words,
                bool remember, const std::string &suffix = {}) {
        auto &s = *ic->propertyFor(&states);
        if (sensitive(ic)) {
            s.clear();
            draw(ic);
            return;
        }
        bool learned = remember && lexicon->learn(s.raw(), text);
        bool hint = !remember && s.empty() && !s.hints.empty() && !words.empty();
        if (learned || hint) {
            lexicon->link(s.context(), text);
            scheduleSave();
        }
        s.clear();
        if ((learned || hint) && suffix.empty()) s.remember(text);
        if (suffix.empty() && !words.empty()) s.hints = predict(words, text);
        ic->commitString(text + suffix);
        draw(ic);
    }

    void chooseNative(InputContext *ic, size_t i, const std::string &suffix = {}) {
        auto &p = ic->propertyFor(&states)->py;
        if (sensitive(ic) || i >= p.candidates().size()) return;
        p.select(i);
        if (!p.selected()) {
            draw(ic);
            return;
        }
        auto words = p.selectedWords();
        auto text = p.selectedSentence();
        p.learn();
        commit(ic, text, words, true, suffix);
    }

    void draw(InputContext *ic) {
        auto &s = *ic->propertyFor(&states);
        auto &panel = ic->inputPanel();
        panel.reset();
        auto list = std::make_unique<CommonCandidateList>();
        list->setPageSize(7);
        list->setLabels({"1. ","2. ","3. ","4. ","5. ","6. ","7. "});
        list->setLayoutHint(CandidateLayoutHint::Horizontal);
        list->setCursorPositionAfterPaging(CursorPositionAfterPaging::ResetToFirst);
        if (!s.empty()) {
            if (!s.literal.empty()) {
                Text pre(s.raw());
                pre.setCursor(s.literal.cursor());
                panel.setPreedit(pre);
            } else {
                auto [line,pos] = s.py.preeditWithCursor();
                Text pre(line);
                pre.setCursor(pos);
                panel.setPreedit(pre);
            }
            std::unordered_set<std::string> seen;
            auto direct = [&](const std::string &word, bool remember) {
                if (!seen.insert(word).second) return;
                list->append<Choice>(word, [this,word,remember](InputContext *c) {
                    commit(c, word, {word}, remember);
                });
            };
            const auto suggestions = s.py.selectedLength() ? lianpin::Suggestions{}
                                                            : lexicon->suggest(s.raw(), s.py);
            for (const auto &word : suggestions.preferred) direct(word, true);
            if (!s.literal.empty()) direct(s.raw(), false);
            const auto &native = s.py.candidates();
            for (size_t i = 0; i < native.size() && i < 140; ++i) {
                auto word = native[i].toString();
                if (seen.insert(word).second)
                    list->append<Choice>(word, [this,i](InputContext *c){ chooseNative(c,i); });
                if (i == 0)
                    for (const auto &term : suggestions.fallback) direct(term, true);
                if (i == 0 && !suggestions.correction.empty() && word != suggestions.correction) {
                    direct(suggestions.correction, true);
                    panel.setAuxUp(Text("纠错候选：" + suggestions.correction));
                }
            }
            if (native.empty())
                for (const auto &term : suggestions.fallback) direct(term, true);
            if (native.empty() && !suggestions.correction.empty())
                direct(suggestions.correction, true);
        } else if (!s.hints.empty()) {
            panel.setAuxUp(Text("联想"));
            for (const auto &word : s.hints)
                list->append<Choice>(word, [this,word](InputContext *c) {
                    commit(c, word, {word}, false);
                });
        }
        if (list->size()) {
            list->setGlobalCursorIndex(0);
            panel.setCandidateList(std::move(list));
        }
        ic->updatePreedit();
        ic->updateUserInterface(UserInterfaceComponent::InputPanel);
    }

    using Watch = std::unique_ptr<HandlerTableEntry<EventHandler>>;
    std::vector<Watch> watchers;
    static bool skipEnglish(InputContext *ic) {
        auto flags=ic->capabilityFlags();
        return sensitive(ic) || flags.testAny(CapabilityFlag::Terminal) ||
               flags.testAny(CapabilityFlag::Url) || flags.testAny(CapabilityFlag::Email);
    }
    static void clearEnglish(InputContext *ic, Composition &s) {
        s.prefix.clear();
        auto list=s.englishList.lock();
        s.englishList.reset();
        if(list && ic->inputPanel().candidateList()==list) {
            ic->inputPanel().reset();
            ic->updateUserInterface(UserInterfaceComponent::InputPanel);
        }
    }
    void showEnglish(InputContext *ic,Composition &s) {
        const auto prefix=s.prefix;
        auto words=lexicon->completeEnglish(prefix, s.context());
        if(words.empty()) {
            clearEnglish(ic,s);
            s.prefix=prefix;
            return;
        }
        auto list=std::make_unique<CommonCandidateList>();
        list->setPageSize(5);
        list->setLabels({"","","","",""});
        list->setLayoutHint(CandidateLayoutHint::Vertical);
        for(const auto &word:words) {
            list->append<Choice>(word,[this,prefix,word](InputContext *ctx) {
                auto &state=*ctx->propertyFor(&states);
                if(state.prefix!=prefix || skipEnglish(ctx)) return;
                finishEnglish(state, word);
                clearEnglish(ctx,state);
                // The application already received the prefix via normal key events.
                ctx->commitString(word.substr(prefix.size()));
            });
        }
        list->setGlobalCursorIndex(0);
        ic->inputPanel().setCandidateList(std::move(list));
        s.englishList=ic->inputPanel().candidateList();
        ic->updateUserInterface(UserInterfaceComponent::InputPanel);
    }
    void englishKey(KeyEvent &event) {
        if(event.isRelease()) return;
        auto *ic=event.inputContext();
        auto &s=*ic->propertyFor(&states);
        auto k=event.key();
        auto list=s.englishList.lock();
        if(skipEnglish(ic) || k.states().testAny(KeyState::Ctrl) ||
           k.states().testAny(KeyState::Alt) || k.states().testAny(KeyState::Super) ||
           (ic->inputPanel().candidateList() && ic->inputPanel().candidateList()!=list)) {
            s.previous.clear();
            clearEnglish(ic,s);
            return;
        }
        if(k.isModifier()) return;
        if(k.isLAZ() || k.isUAZ()) {
            // Once a word exceeds our dictionary limit, ignore the rest
            // until a boundary, rather than matching the middle of a word.
            if(s.prefix.size()>=21) return;
            // Newer keyboard engines reset the candidate panel. Filter the
            // event without accepting it so the application still gets the key.
            s.prefix+=char(k.sym());
            showEnglish(ic,s);
            if (s.englishList.lock()) event.filter();
        } else if(k.check(FcitxKey_BackSpace) && !s.prefix.empty()) {
            if(s.prefix.size()>=21) return;
            s.prefix.pop_back();
            showEnglish(ic,s);
            if (s.englishList.lock()) event.filter();
        } else if(list && k.check(FcitxKey_Tab)) {
            event.filterAndAccept();
            list->candidate(std::max(0,list->cursorIndex())).select(ic);
        } else if(list && (k.check(FcitxKey_Down) || k.check(FcitxKey_Up))) {
            event.filterAndAccept();
            auto cursor=list->toCursorMovable();
            if(k.check(FcitxKey_Down)) cursor->nextCandidate();
            else cursor->prevCandidate();
            ic->updateUserInterface(UserInterfaceComponent::InputPanel);
        } else {
            if (k.check(FcitxKey_space) || k.check(FcitxKey_Return) ||
                k.check(FcitxKey_period) || k.check(FcitxKey_comma)) {
                if (!s.prefix.empty()) finishEnglish(s, s.prefix);
                if (!k.check(FcitxKey_space)) s.previous.clear();
            } else s.previous.clear();
            if(list && k.check(FcitxKey_Escape)) event.filterAndAccept();
            clearEnglish(ic,s);
        }
    }
    void watchEnglish(Instance *instance) {
        watchers.push_back(instance->watchEvent(EventType::InputContextKeyEvent,
            EventWatcherPhase::PreInputMethod,[this,instance](Event &event) {
                auto &key=static_cast<KeyEvent &>(event);
                if (instance->inputMethod(key.inputContext()) != "keyboard-us") return;
                const auto &group = instance->inputMethodManager().currentGroup();
                if (group.defaultInputMethod() == "lianpin") englishKey(key);
            }));
        for(auto type:{EventType::InputContextFocusOut,EventType::InputContextReset,
                       EventType::InputContextCapabilityChanged,
                       EventType::InputContextInputMethodDeactivated}) {
            watchers.push_back(instance->watchEvent(type,EventWatcherPhase::PreInputMethod,
                [this](Event &event) {
                    auto ic=static_cast<InputContextEvent &>(event).inputContext();
                    auto &s = *ic->propertyFor(&states);
                    s.previous.clear();
                    clearEnglish(ic,s);
                }));
        }
    }

    void punctuate(InputContext *ic, const std::string &mark) {
        auto &s = *ic->propertyFor(&states);
        if (!s.empty() && !s.py.selectedLength()) {
            auto options = lexicon->suggest(s.raw(), s.py);
            if (!options.preferred.empty()) {
                commit(ic, options.preferred.front(), {}, true, mark);
                return;
            }
        }
        if (!s.py.candidates().empty()) chooseNative(ic, 0, mark);
        else commit(ic, s.verbatim(), {}, false, mark);
    }
    void loadPacks() {
        const auto path = StandardPath::global().userDirectory(StandardPath::Type::Data)
                          + "/lianpin/packs.dict";
        std::error_code error;
        if (!std::filesystem::exists(path, error)) return;
        const auto index = ime.dict()->dictSize();
        ime.dict()->addEmptyDict();
        try {
            // Do not feed optional long-tail words into sentence segmentation.
            ime.dict()->load(index, path.c_str(), PinyinDictFormat::Binary);
            ime.dict()->setFlags(index, PinyinDictFlag::FullMatch);
        } catch (const std::exception &e) {
            ime.dict()->removeFrom(index);
            FCITX_WARN() << "Lianpin: ignoring optional packs.dict: " << e.what();
        }
    }
public:
    explicit Lianpin(Instance *instance) {
        ime.dict()->load(0,"/usr/share/libime/sc.dict",PinyinDictFormat::Binary);
        ime.setFuzzyFlags(PinyinFuzzyFlags(PinyinFuzzyFlag::Inner) | PinyinFuzzyFlag::PartialFinal |
                          PinyinFuzzyFlag::NG_GN | PinyinFuzzyFlag::VE_UE);
        ime.setNBest(3);
        next.setUserLanguageModel(ime.model());
        lexicon = std::make_unique<lianpin::Lexicon>(ime);
        loadPacks();
        saveTimer = instance->eventLoop().addTimeEvent(CLOCK_MONOTONIC, 0, 0,
            [this](EventSourceTime *, uint64_t) { save(); return true; });
        saveTimer->setEnabled(false);
        instance->inputContextManager().registerProperty("lianpin-state",&states);
        watchEnglish(instance);
    }
    ~Lianpin() override { save(); }
    void save() override { lexicon->save(); }
    void activate(const InputMethodEntry &, InputContextEvent &) override {
        lexicon->refreshPhrases();
    }
    void deactivate(const InputMethodEntry &entry, InputContextEvent &e) override {
        auto *ic = e.inputContext();
        auto &s = *ic->propertyFor(&states);
        // Fcitx distinguishes a trigger tap from Shift used in a chord.
        // Commit before the default reset discards the preedit.
        if (e.type() == EventType::InputContextSwitchInputMethod &&
            ic->hasFocus() && !sensitive(ic) && !s.empty()) {
            const auto reason = static_cast<InputContextSwitchInputMethodEvent &>(e).reason();
            if (reason == InputMethodSwitchedReason::Trigger ||
                reason == InputMethodSwitchedReason::AltTrigger)
                ic->commitString(s.verbatim());
        }
        reset(entry, e);
    }
    void reset(const InputMethodEntry &, InputContextEvent &e) override {
        auto ic=e.inputContext();
        ic->propertyFor(&states)->clear();
        draw(ic);
    }
    void keyEvent(const InputMethodEntry &, KeyEvent &e) override {
        auto ic = e.inputContext();
        auto k = e.key();
        if (e.isRelease() || k.isModifier()) return;
        auto &s = *ic->propertyFor(&states);
        auto &p = s.py;
        if (sensitive(ic)) {
            s.previous.clear();
            if (!s.empty() || !s.hints.empty()) { s.clear(); draw(ic); }
            return;
        }
        auto cl = ic->inputPanel().candidateList();
        auto sym = k.sym();
        if (k.states().testAny(KeyState::Ctrl) || k.states().testAny(KeyState::Alt) ||
            k.states().testAny(KeyState::Super)) {
            s.previous.clear();
            if (!s.hints.empty()) { s.clear(); draw(ic); }
            return;
        }
        auto &buffer = s.literal.empty() ? static_cast<fcitx::InputBuffer &>(p) : s.literal;
        const bool letter = k.isLAZ() || k.isUAZ();
        const bool suffix = !s.empty() && !p.selectedLength() && buffer.cursor() == buffer.size()
            && ((sym >= FcitxKey_0 && sym <= FcitxKey_9) || sym == FcitxKey_plus)
            && lexicon->acceptsSuffix(s.raw(), char(sym));
        if (letter || suffix || (k.check(FcitxKey_apostrophe) && !s.empty())) {
            if (s.empty()) lexicon->refreshPhrases();
            if (buffer.size() >= 96 || (k.isUAZ() && p.selectedLength())) {
                ic->commitString(s.verbatim());
                s.clear();
            }
            s.type(char(sym));
        } else if (cl && sym >= FcitxKey_1 && sym <= FcitxKey_7) {
            int index = sym - FcitxKey_1;
            if (index < cl->size()) {
                e.filterAndAccept();
                cl->candidate(index).select(ic);
                return;
            }
            if (s.empty()) { s.clear(); draw(ic); return; }
        } else if (cl && (k.check(FcitxKey_Tab) || k.check(FcitxKey_Down) || k.check(FcitxKey_Up))) {
            auto cursor = cl->toCursorMovable();
            if (sym == FcitxKey_Up) cursor->prevCandidate();
            else cursor->nextCandidate();
            e.filterAndAccept();
            ic->updateUserInterface(UserInterfaceComponent::InputPanel);
            return;
        } else if (!s.empty() && cl && (k.check(FcitxKey_equal) || k.check(FcitxKey_minus) ||
                   k.check(FcitxKey_Page_Up) || k.check(FcitxKey_Page_Down))) {
            auto pages = cl->toPageable();
            if (sym == FcitxKey_equal || sym == FcitxKey_Page_Down) {
                if (pages->hasNext()) pages->next();
            } else if (pages->hasPrev()) pages->prev();
            e.filterAndAccept();
            ic->updateUserInterface(UserInterfaceComponent::InputPanel);
            return;
        } else if (cl && (k.check(FcitxKey_space) ||
                          (s.empty() && k.check(FcitxKey_Return) && cl->cursorIndex() > 0))) {
            if (!s.empty() || cl->cursorIndex() > 0) {
                e.filterAndAccept();
                cl->candidate(std::max(0,cl->cursorIndex())).select(ic);
                return;
            }
            s.clear();
            draw(ic);
            return;
        } else if (k.check(FcitxKey_Escape) && (!s.empty() || !s.hints.empty())) {
            s.clear();
        } else if (!s.empty() && k.check(FcitxKey_BackSpace)) {
            s.backspace();
        } else if (!s.empty() && k.check(FcitxKey_Left)) {
            if (buffer.cursor() > p.selectedLength()) buffer.setCursor(buffer.cursor()-1);
        } else if (!s.empty() && k.check(FcitxKey_Right)) {
            if (buffer.cursor() < buffer.size()) buffer.setCursor(buffer.cursor()+1);
        } else if (!s.empty() && (k.check(FcitxKey_Return) || k.check(FcitxKey_KP_Enter) ||
                                  k.check(FcitxKey_space))) {
            ic->commitString(s.verbatim());
            s.clear();
        } else {
            static const std::map<KeySym,std::string> marks{
                {FcitxKey_comma,"，"},{FcitxKey_period,"。"},{FcitxKey_question,"？"},
                {FcitxKey_exclam,"！"},{FcitxKey_semicolon,"；"},{FcitxKey_colon,"："},
                {FcitxKey_backslash,"、"},{FcitxKey_parenleft,"（"},{FcitxKey_parenright,"）"}};
            if (auto it = marks.find(sym); it != marks.end()) {
                e.filterAndAccept();
                punctuate(ic, it->second);
                return;
            }
            s.previous.clear();
            if (!s.hints.empty()) { s.clear(); draw(ic); }
            return;
        }
        e.filterAndAccept();
        draw(ic);
    }
};
class Factory : public AddonFactory {
    AddonInstance *create(AddonManager *m) override { return new Lianpin(m->instance()); }
};
FCITX_ADDON_FACTORY(Factory)
