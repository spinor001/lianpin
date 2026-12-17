#include <libime/pinyin/pinyindictionary.h>
#include <fcitx/addonfactory.h>
#include <fcitx/addonmanager.h>
#include <fcitx/inputmethodengine.h>
#include <fcitx/inputcontextmanager.h>
#include <fcitx/inputcontext.h>
#include <fcitx/inputpanel.h>
#include <fcitx/instance.h>
#include <fcitx/candidatelist.h>
#include <libime/pinyin/pinyinime.h>
#include <libime/pinyin/pinyincontext.h>
#include <libime/core/prediction.h>
#include <map>
#include <algorithm>
#include <functional>
using namespace fcitx;
using namespace libime;
using Words = std::vector<std::string>;

struct Composition : InputContextProperty {
    explicit Composition(PinyinIME *ime): py(ime) {}
    PinyinContext py;
    Words hints;
    void clear() { py.clear(); hints.clear(); }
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
    FactoryFor<Composition> states{[this](InputContext &){return new Composition(&ime);}};
    Words predict(const Words &words, const std::string &text) {
        static const std::map<std::string, Words> common{
            {"你好",{"世界","吗","朋友","呀"}},{"中国",{"人民","银行","移动","科学院"}},
            {"今天",{"天气","下午","晚上","的"}},{"明天",{"上午","见","下午"}},
            {"谢谢",{"你","大家","支持"}},{"我们",{"一起","可以","的"}},
            {"机器人",{"控制","仿真","开发","系统"}},{"系统",{"设置","配置","更新"}},
            {"输入法",{"切换","设置","联想"}},{"人工",{"智能","服务"}},
            {"测试",{"结果","报告","通过"}},{"北京",{"大学","市","时间"}},
            {"天气",{"不错","预报","很好"}},{"晚上",{"好","见"}}};
        Words out;
        if (auto it=common.find(text);it!=common.end()) out=it->second;
        for(auto &s: next.predict(words, 32)) {
            // Prefer words over punctuation supplied by the statistical model.
            if(!s.empty() && s!=text && static_cast<unsigned char>(s[0])>=0xe4 &&
               static_cast<unsigned char>(s[0])<=0xe9 &&
               std::find(out.begin(),out.end(),s)==out.end()) out.push_back(s);
            if(out.size()==7) break;
        }
        return out;
    }
    void draw(InputContext *ic) {
        auto &s=*ic->propertyFor(&states);
        auto &panel=ic->inputPanel();
        panel.reset();
        auto list=std::make_unique<CommonCandidateList>();
        list->setPageSize(7);
        list->setLabels({"1. ","2. ","3. ","4. ","5. ","6. ","7. "});
        list->setLayoutHint(CandidateLayoutHint::Horizontal);
        list->setCursorPositionAfterPaging(CursorPositionAfterPaging::ResetToFirst);
        if(!s.py.empty()) {
            auto [line,pos]=s.py.preeditWithCursor();
            Text pre(line);
            pre.setCursor(pos);
            panel.setPreedit(pre);
            for(size_t i=0;i<s.py.candidates().size() && i<140;i++)
                list->append<Choice>(s.py.candidates()[i].toString(),
                    [this,i](InputContext *c){choose(c,i,false);});
        } else if(!s.hints.empty()) {
            panel.setAuxUp(Text("联想"));
            for(size_t i=0;i<s.hints.size();i++)
                list->append<Choice>(s.hints[i],[this,i](InputContext *c){choose(c,i,true);});
        }
        if(list->size()) {
            list->setGlobalCursorIndex(0);
            panel.setCandidateList(std::move(list));
        }
        ic->updatePreedit();
        ic->updateUserInterface(UserInterfaceComponent::InputPanel);
    }
    void choose(InputContext *ic,size_t i,bool hint) {
        auto &s=*ic->propertyFor(&states);
        std::string text;
        Words words;
        if(hint) {
            if(i>=s.hints.size()) return;
            text=s.hints[i]; words={text};
        } else {
            if(i>=s.py.candidates().size()) return;
            s.py.select(i);
            if(!s.py.selected()) {draw(ic);return;}
            words=s.py.selectedWords();
            text=s.py.selectedSentence();
            s.py.learn();
        }
        s.clear();
        if(!words.empty()) s.hints=predict(words,text);
        ic->commitString(text);
        draw(ic);
    }
public:
    explicit Lianpin(Instance *instance) {
        ime.dict()->load(0,"/usr/share/libime/sc.dict",PinyinDictFormat::Binary);
        ime.setFuzzyFlags(PinyinFuzzyFlags(PinyinFuzzyFlag::Inner) | PinyinFuzzyFlag::PartialFinal |
                          PinyinFuzzyFlag::NG_GN | PinyinFuzzyFlag::VE_UE);
        ime.setNBest(3);
        next.setUserLanguageModel(ime.model());
        instance->inputContextManager().registerProperty("lianpin-state",&states);
    }
    void reset(const InputMethodEntry &,InputContextEvent &e) override {
        auto ic=e.inputContext();
        ic->propertyFor(&states)->clear();
        draw(ic);
    }
    void keyEvent(const InputMethodEntry &,KeyEvent &e) override {
        auto ic=e.inputContext();
        auto k=e.key();
        if(e.isRelease() || k.isModifier()) return;
        auto &s=*ic->propertyFor(&states);
        auto &p=s.py;
        if(ic->capabilityFlags().testAny(CapabilityFlag::PasswordOrSensitive)) {
            if(!p.empty() || !s.hints.empty()) {s.clear();draw(ic);}
            return;
        }
        auto cl=ic->inputPanel().candidateList();
        auto sym=k.sym();
        if(k.states().testAny(KeyState::Ctrl) || k.states().testAny(KeyState::Alt) || k.states().testAny(KeyState::Super)) {
            if(!s.hints.empty()){s.clear();draw(ic);}
            return;
        }
        if (k.check(FcitxKey_space) && !p.empty() && !cl) {
            ic->commitString(p.selectedSentence()+p.userInput().substr(p.selectedLength()));
            s.clear();
        } else if(k.isLAZ() || (k.check(FcitxKey_apostrophe) && !p.empty())){
            s.hints.clear();
            if(p.size()>=96) {
                ic->commitString(p.selectedSentence()+p.userInput().substr(p.selectedLength()));
                s.clear();
            }
            p.type(uint32_t(sym));
        } else if(cl && sym>=FcitxKey_1 && sym<=FcitxKey_7) {
            int index=sym-FcitxKey_1;
            if(index<cl->size()) {e.filterAndAccept();cl->candidate(index).select(ic);return;}
            if(p.empty()){s.clear();draw(ic);return;}
        } else if(cl && (k.check(FcitxKey_Tab)||k.check(FcitxKey_Down)||k.check(FcitxKey_Up))){
            auto cursor=cl->toCursorMovable();
            if(sym==FcitxKey_Up)cursor->prevCandidate();else cursor->nextCandidate();
            e.filterAndAccept();ic->updateUserInterface(UserInterfaceComponent::InputPanel);return;
        } else if(!p.empty() && cl && (k.check(FcitxKey_equal)||k.check(FcitxKey_minus)||
                  k.check(FcitxKey_Page_Up)||k.check(FcitxKey_Page_Down))){
            auto pages=cl->toPageable();
            if(sym==FcitxKey_equal||sym==FcitxKey_Page_Down){if(pages->hasNext()) pages->next();}
            else if(pages->hasPrev())pages->prev();
            e.filterAndAccept();ic->updateUserInterface(UserInterfaceComponent::InputPanel);return;
        } else if(cl && (k.check(FcitxKey_space) || (p.empty() && k.check(FcitxKey_Return) && cl->cursorIndex()>0))){
            if(!p.empty() || cl->cursorIndex()>0) {
                e.filterAndAccept(); cl->candidate(std::max(0,cl->cursorIndex())).select(ic);return;
            }
            s.clear();draw(ic);return;
        } else if(k.check(FcitxKey_Escape) && (!p.empty() || !s.hints.empty()))s.clear();
        else if(!p.empty() && k.check(FcitxKey_BackSpace)){
            if(p.cursor()>p.selectedLength()) p.backspace(); else if(p.selectedLength()) p.cancel();
        } else if(!p.empty() && k.check(FcitxKey_Left)){
            if(p.cursor()>p.selectedLength())p.setCursor(p.cursor()-1);
        } else if(!p.empty() && k.check(FcitxKey_Right)){
            if(p.cursor()<p.size())p.setCursor(p.cursor()+1);
        } else if(!p.empty() && (k.check(FcitxKey_Return)||k.check(FcitxKey_KP_Enter))){
            ic->commitString(p.selectedSentence()+p.userInput().substr(p.selectedLength()));
            s.clear();
        } else {
            static const std::map<KeySym,std::string> marks{
                {FcitxKey_comma,"，"},{FcitxKey_period,"。"},{FcitxKey_question,"？"},
                {FcitxKey_exclam,"！"},{FcitxKey_semicolon,"；"},{FcitxKey_colon,"："},
                {FcitxKey_backslash,"、"},{FcitxKey_parenleft,"（"},{FcitxKey_parenright,"）"}};
            auto it=marks.find(sym);
            if(it!=marks.end()){
                std::string value;
                if (!p.empty()) {
                    value = p.candidates().empty() ?
                        p.selectedSentence()+p.userInput().substr(p.selectedLength()) : p.sentence();
                }
                ic->commitString(value+it->second);
                s.clear();
            } else {
                if(!s.hints.empty()){s.clear();draw(ic);}
                return;
            }
        }
        e.filterAndAccept();
        draw(ic);
    }
};
class Factory : public AddonFactory {
    AddonInstance *create(AddonManager *m) override { return new Lianpin(m->instance()); }
};
FCITX_ADDON_FACTORY(Factory)
