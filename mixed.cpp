#include "lexicon.h"
#include "terms.h"
#include <libime/pinyin/pinyincontext.h>
#include <libime/pinyin/pinyindata.h>
#include <algorithm>
#include <fstream>
#include <limits>

namespace lianpin {
namespace {
constexpr char letters[] = "abcdefghijklmnopqrstuvwxyz";
bool upper(char c) { return c >= 'A' && c <= 'Z'; }
bool endsWith(std::string_view text, std::string_view suffix) {
    return text.size() >= suffix.size() && text.substr(text.size()-suffix.size()) == suffix;
}

// Fcitx's optional English spell dictionary: FSCD0000, LE32 count, then
// LE16 frequency and a zero-terminated spelling for each entry.
bool loadEnglish(std::unordered_map<std::string, unsigned> &words) {
    std::ifstream in("/usr/share/fcitx5/spell/en_dict.fscd", std::ios::binary | std::ios::ate);
    if (!in || in.tellg() > 8*1024*1024) return false;
    in.seekg(0);
    char header[8];
    if (!in.read(header, 8) || std::string_view(header, 8) != "FSCD0000") return false;
    auto read16 = [&]() {
        const unsigned lo = in.get(), hi = in.get();
        return lo | (hi << 8);
    };
    unsigned count = read16();
    count |= read16() << 16;
    if (!in || !count || count > 500000) return false;
    std::string word;
    for (unsigned i = 0; i < count; ++i) {
        const auto weight = read16();
        if (!std::getline(in, word, '\0') || in.eof()) return false;
        if (word.size() >= 4 && word.size() <= 20 && weight >= 2500 &&
            word.find_first_not_of(letters) == std::string::npos)
            words.emplace(word, weight);
    }
    return !words.empty();
}
} // namespace

// Lexical order bounds the scan to one prefix. Only the five best results
// are displayed. Rank confirmed words without saving partial prefixes.
Words Lexicon::completeEnglish(const std::string &prefix, const std::string &previous) const {
    if (prefix.size()<3 || prefix.size()>20) return {};
    std::string lower=prefix;
    for (char &ch:lower) if (upper(ch)) ch+='a'-'A';
    using Entry=std::pair<uint64_t,std::string>;
    auto score = [&](const std::string &key, const std::string &word) -> uint64_t {
        auto row = memory_.find(key);
        if (row == memory_.end()) return 0;
        auto found = row->second.find(word);
        return found == row->second.end() ? 0 : found->second;
    };
    const auto contextKey = "@" + previous;
    std::vector<Entry> matches;
    for(auto it=completions_.lower_bound(lower);it!=completions_.end();++it) {
        const auto &[word,weight]=*it;
        if(word.compare(0,lower.size(),lower)!=0) break;
        if(word.size()<=lower.size()) continue;
        auto personal = score("en", word);
        if (!previous.empty()) personal += 4 * score(contextKey, word);
        matches.emplace_back(weight + 70000 * personal, word);
    }
    const size_t count=std::min<size_t>(5,matches.size());
    std::partial_sort(matches.begin(),matches.begin()+count,matches.end(),
        [](const Entry &a,const Entry &b) {
            if(a.first!=b.first) return a.first>b.first;
            if(a.second.size()!=b.second.size()) return a.second.size()<b.second.size();
            return a.second<b.second;
        });
    Words result;
    for(size_t i=0;i<count;++i) {
        auto suffix=matches[i].second.substr(prefix.size());
        if(std::all_of(prefix.begin(),prefix.end(),upper))
            for(char &ch:suffix) ch-='a'-'A';
        result.push_back(prefix+suffix);
    }
    return result;
}

void Lexicon::initMixed() {
    for (const auto &entry : libime::getPinyinMap()) {
        if (!entry.flags() && entry.final() != libime::PinyinFinal::Zero &&
            entry.pinyin() != "m" && entry.pinyin() != "n" && entry.pinyin() != "ng")
            syllables_.insert(entry.pinyin());
    }
    for (const auto &term : latin) latin_.emplace(term.code, term.text);
    if (!loadEnglish(english_)) {
        english_.clear();
        std::ifstream in("/usr/share/dict/american-english");
        std::string word;
        while (std::getline(in, word))
            if (word.size() >= 4 && word.size() <= 20 &&
                word.find_first_not_of(letters) == std::string::npos)
                english_.emplace(word, 20000);
    }
    completions_.insert(english_.begin(),english_.end());
    for(const auto &term:latin)
        if(std::string_view(term.code).find_first_not_of(letters)==std::string_view::npos)
            completions_[term.code]=66000;
    for(auto word:{"hello","world","computer","program","programming","robot",
                   "robotics","simulation","development","english","completion"})
        completions_[word]=67000;
    // Pre-index common transpositions once instead of trying every edit
    // of every substring on each keystroke. Never change a real English word.
    auto index = [&](const std::string &word, bool technical) {
        if (word.size() < 5 || word.find_first_not_of(letters) != std::string::npos) return;
        auto add = [&](const std::string &typo) {
            if (english_.count(typo) || latin_.count(typo)) return;
            auto [it, fresh] = typos_.emplace(typo, word);
            if (!fresh && it->second != word) it->second.clear(); // ambiguous
        };
        for (size_t i=0; i<word.size(); ++i) {
            if (i) {
                auto edit = word;
                std::swap(edit[i-1], edit[i]);
                add(edit);
            }
            if (!technical || !i || i+1 == word.size()) continue;
            add(std::string(word).erase(i, 1));
            add(std::string(word).insert(i, 1, word[i]));
            for (char c : neighbors(word[i])) {
                add(std::string(word).insert(i, 1, c));
                auto edit = word;
                edit[i] = c;
                add(edit);
            }
        }
    };
    for (const auto &[word, weight] : english_)
        if (weight >= 45000 && !latin_.count(word)) index(word, false);
    for (const auto &[word, text] : latin_) index(word, true);

    // A digit or '+' is part of the composing text only when it continues
    // a known spelling. Include the corrected name for versioned products.
    auto registerSuffixes = [&](const std::string &code) {
        for (size_t i=0; i<code.size(); ++i)
            if (code[i]=='+' || (code[i]>='0' && code[i]<='9'))
                suffixes_.insert(code.substr(0, i+1));
    };
    std::vector<std::pair<std::string,std::string>> versioned;
    for (const auto &[word, text] : latin_) {
        registerSuffixes(word);
        auto digit = word.find_first_of("0123456789");
        if (digit==word.npos || digit<5) continue;
        const auto base = word.substr(0,digit);
        for (const auto &[typo, corrected] : typos_)
            if (corrected==base) versioned.emplace_back(typo+word.substr(digit), word);
    }
    for (const auto &[typo, word] : versioned) {
        registerSuffixes(typo);
        typos_.emplace(typo, word);
    }
}

std::string Lexicon::repairPinyin(const std::string &input, const libime::PinyinContext &part,
                                  bool mixedContext) const {
    if (part.candidates().empty() || spellings_.count(input)) return {};
    // Work only at the boundaries chosen by the decoder. An incomplete
    // initial followed by e.g. "ne" may be "wne", a transposition of "wen".
    const auto &best = part.candidates().front();
    std::vector<size_t> boundaries{0};
    for (auto *node : best.sentence()) {
        const auto &path = node->path();
        for (size_t i=1; i<path.size(); ++i) boundaries.push_back(path[i]->index());
    }
    auto repaired = input;
    unsigned changes = 0;
    bool incomplete = false;
    for (size_t i=0; i+1<boundaries.size() && changes<3; ++i) {
        const auto begin = boundaries[i];
        const auto syllable = input.substr(begin, boundaries[i+1]-begin);
        if (syllables_.count(syllable) && syllable.size() > 1) continue;
        incomplete = true;
        bool fixed = false;
        for (size_t j=i+2; j<boundaries.size() && boundaries[j]-begin<=6 && !fixed; ++j) {
            auto piece = input.substr(begin, boundaries[j]-begin);
            if (piece.size() < 3) continue;
            for (size_t k=1; k<piece.size(); ++k) {
                std::swap(piece[k-1], piece[k]);
                if (syllables_.count(piece)) {
                    repaired.replace(begin, piece.size(), piece);
                    ++changes;
                    i = j-1;
                    fixed = true;
                    break;
                }
                std::swap(piece[k-1], piece[k]);
            }
        }
    }
    if (!changes && mixedContext && incomplete) correct(input, &repaired);
    if (repaired == input) return {};
    libime::PinyinContext alt(&ime_);
    // Require a clear language-model improvement to retain intentional
    // abbreviations such as zheg, which the decoder already handles.
    if (alt.type(repaired) && !alt.candidates().empty() &&
        alt.candidates().front().score() > best.score() + 2.5f)
        return alt.sentence();
    return {};
}

std::string Lexicon::chinese(const std::string &input, bool mixedContext) const {
    if (input.empty() || input.find_first_not_of(letters) != std::string::npos)
        return input;
    if (auto words = favorites(input); !words.empty()) return words.front();
    if (auto it = technical_.find(input); it != technical_.end()) return it->second;
    libime::PinyinContext part(&ime_);
    if (!part.type(input) || part.candidates().empty()) return input;
    auto result = part.sentence();

    if (mixedContext) {
        auto repaired=repairPinyin(input, part, true);
        if (!repaired.empty()) result=std::move(repaired);
    }
    if (endsWith(input, "fangzhen") && endsWith(result, "方针") &&
        (mixedContext || endsWith(result, "做方针") || endsWith(result, "进行方针")))
        result.replace(result.size() - std::string_view("方针").size(), std::string::npos, "仿真");
    return result;
}

std::string Lexicon::mixed(const std::string &raw) const {
    if (raw.empty()) return {};
    auto code = raw;
    for (auto &ch : code) if (upper(ch)) ch += 'a'-'A';
    if (auto it=latin_.find(code); it!=latin_.end()) return it->second;
    if (raw == code && spellings_.count(code)) return {};

    // Find the cheapest segmentation of the whole composition. Complete
    // pinyin has zero cost. An English word must beat decoding its letters
    // as incomplete pinyin, so "women" still produces 我们.
    struct Step {
        int cost = std::numeric_limits<int>::max();
        size_t prev = 0;
        std::string english;
    };
    const size_t n=raw.size();
    std::vector<Step> best(n+1);
    best[0].cost=0;
    for (size_t i=0; i<n; ++i) {
        auto offer = [&](size_t len, int cost, const std::string &text = {}) {
            auto &to = best[i+len];
            if (best[i].cost + cost < to.cost)
                to = {best[i].cost + cost, i, text};
        };
        if (raw[i]=='\'') {
            offer(1,0);
            continue;
        }
        offer(1, upper(raw[i]) ? 18 : 6);
        if (upper(raw[i]) && (!i || !upper(raw[i-1]))) {
            size_t end=i+1;
            while (end<n && upper(raw[end])) ++end;
            if (end>i+1) offer(end-i, 2, raw.substr(i,end-i));
            // A capital can mark the beginning of a custom name. A second
            // capital inside it (MyTool) can also begin a dictionary word.
            if (end==i+1) {
                auto limit=raw.find('\'',i);
                if (limit==raw.npos) limit=n;
                while (end<limit && !upper(raw[end])) ++end;
                if (end<limit) offer(end-i, 5, raw.substr(i,end-i));
                if (i || limit<n) offer(limit-i, 13, raw.substr(i,limit-i));
            }
        }
        bool lowercase = true;
        for (size_t len=1; len<=20 && i+len<=n; ++len) {
            lowercase = lowercase && !upper(raw[i+len-1]);
            auto word=code.substr(i,len);
            if (lowercase && len<=6 && syllables_.count(word)) offer(len,0);
            if (len<3) continue;
            if (auto it=latin_.find(word); it!=latin_.end()) {
                // IMU can also be formed across the middle of "jimu".
                if (word=="imu" && i && raw[i]=='i' &&
                    std::string_view("bpmdtljqxzcsr").find(code[i-1])!=std::string_view::npos)
                    continue;
                // A three-letter acronym must not steal the end of a long
                // corrected word and the next syllable ("windwos" + "shang").
                offer(len,len==3 ? 1 : -int(len)*2,it->second);
            } else if (len>=4) {
                if (auto it=english_.find(word); it!=english_.end()) {
                    const int cost = (it->second>=40000 || len>=7) ? 4 : 8;
                    offer(len,cost,raw.substr(i,len));
                } else if (auto it=typos_.find(word); it!=typos_.end() && !it->second.empty()) {
                    auto name = latin_.find(it->second);
                    if (name!=latin_.end()) offer(len,1,name->second);
                    else if (lowercase) offer(len,8,it->second);
                }
            }
        }
    }
    std::vector<size_t> spans;
    for (size_t i=n; i; i=best[i].prev)
        if (!best[i].english.empty()) spans.push_back(i);
    if (spans.empty()) return {};

    // Chinese segments adjacent to an English name lose context when sent
    // to the pinyin decoder alone, e.g. "shangma" becomes 上马, not 上吗.
    auto decode = [&](std::string gap, bool afterEnglish) -> std::string {
        const auto first=gap.find_first_not_of('\'');
        if (first==gap.npos) return {};
        gap=gap.substr(first,gap.find_last_not_of('\'')-first+1);
        if (gap.find('\'')!=gap.npos) {
            if (gap.find_first_not_of("abcdefghijklmnopqrstuvwxyz'")!=gap.npos) return gap;
            libime::PinyinContext part(&ime_);
            if (part.type(gap) && !part.candidates().empty()) return part.sentence();
            return gap;
        }
        if (afterEnglish) {
            static const std::map<std::string,std::string> forms{
                {"shang","上"}, {"zhong","中"}, {"xia","下"}};
            static const std::map<std::string,std::string> actions{
                {"ma","吗"}, {"yong","用"}, {"biancheng","编程"},
                {"yongma","用吗"}, {"fangzhen","仿真"}, {"lianjie","链接"},
                {"tijiao","提交"}, {"xiedaima","写代码"}};
            for (const auto &[code,word] : forms) {
                if (gap.compare(0,code.size(),code)) continue;
                auto it=actions.find(gap.substr(code.size()));
                if (it!=actions.end()) return word+it->second;
            }
            if (auto it=actions.find(gap); it!=actions.end()) return it->second;
        }
        return chinese(gap,true);
    };
    std::string result;
    size_t start=0;
    for (auto it=spans.rbegin(); it!=spans.rend(); ++it) {
        const auto &step=best[*it];
        if (start && step.prev==start && !upper(raw[start])) result+=' ';
        result+=decode(raw.substr(start,step.prev-start),start!=0);
        result+=step.english;
        start=*it;
    }
    return result+decode(raw.substr(start),true);
}
} // namespace lianpin
