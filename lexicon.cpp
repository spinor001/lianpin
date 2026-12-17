#include "lexicon.h"
#include "terms.h"
#include <fcitx-utils/fs.h>
#include <fcitx-utils/log.h>
#include <fcitx-utils/standardpath.h>
#include <fcitx-utils/utf8.h>
#include <libime/pinyin/pinyincontext.h>
#include <libime/core/userlanguagemodel.h>
#include <libime/pinyin/pinyindictionary.h>
#include <algorithm>
#include <fstream>
#include <sstream>
#include <string_view>

namespace lianpin {
namespace {
using fcitx::StandardPath;
using PathType = StandardPath::Type;
constexpr char frequencyFile[] = "lianpin/frequency.tsv";
constexpr char letters[] = "abcdefghijklmnopqrstuvwxyz";

std::string normalized(std::string input) {
    input.erase(std::remove(input.begin(), input.end(), '\''), input.end());
    for (auto &ch : input)
        if (ch >= 'A' && ch <= 'Z') ch += 'a' - 'A';
    return input;
}

// Store aggregate preferences for confirmed Chinese candidates only.
bool learnable(const std::string &code, const std::string &word) {
    if (code.empty() || code.size() > 64 || code.find_first_not_of(letters) != std::string::npos ||
        word.empty() || word.size() > 48 || !fcitx::utf8::validate(word)) return false;
    for (auto ch : fcitx::utf8::MakeUTF8CharRange(word))
        if (ch < 0x3400 || ch > 0x9fff) return false;
    return true;
}

bool startsWith(std::string_view text, std::string_view prefix) {
    return text.substr(0, prefix.size()) == prefix;
}

bool endsWith(std::string_view text, std::string_view suffix) {
    return text.size() >= suffix.size() && text.substr(text.size() - suffix.size()) == suffix;
}
} // namespace

Lexicon::Lexicon(libime::PinyinIME &ime) : ime_(ime) {
    initMixed();
    // Index system words once. Each edit is then just one hash lookup, without
    // repeatedly running the sentence decoder for hundreds of possible typos.
    std::stringstream dictionary;
    ime.dict()->save(libime::TrieDictionary::SystemDict, dictionary, libime::PinyinDictFormat::Text);
    std::string word, py;
    float cost;
    while (dictionary >> word >> py >> cost) {
        if (py.find('\'') == std::string::npos) continue;
        auto code = normalized(py);
        float score = ime.model()->singleWordScore(word);
        auto it = spellings_.find(code);
        if (it == spellings_.end() || score > it->second.score)
            spellings_[code] = {word, score};
    }
    const auto index = ime.dict()->dictSize();
    ime.dict()->addEmptyDict();
    for (const auto &term : technical) {
        auto code = normalized(term.code);
        technical_[code] = term.text;
        spellings_[code] = {term.text, -2.0f};
        ime.dict()->addWord(index, term.code, term.text, 0);
    }
    std::ifstream history(StandardPath::global().userDirectory(PathType::Data) + "/" + frequencyFile);
    unsigned count;
    while (history >> py >> word >> count) {
        if (count && learnable(py, word))
            frequency_[py][word] = std::min(1000000u, count);
    }
    refreshPhrases();
}

void Lexicon::refreshPhrases() {
    const auto path = StandardPath::global().userDirectory(PathType::Config) + "/lianpin/phrases.txt";
    std::error_code error;
    auto time = std::filesystem::last_write_time(path, error);
    if (error) {
        if (error == std::errc::no_such_file_or_directory) {
            phrases_.clear();
            phraseTime_.reset();
        }
        return;
    }
    if (phraseTime_ == time) return;
    std::ifstream input(path);
    if (!input) return;
    decltype(phrases_) next;
    std::string row;
    while (std::getline(input, row)) {
        if (row.empty() || row[0] == '#' || row.size() > 2048) continue;
        if (row.back() == '\r') row.pop_back();
        auto sep = row.find('=');
        if (sep == std::string::npos || sep == 0 || sep > 48) continue;
        auto code = row.substr(0, sep);
        if (code.front() < 'a' || code.front() > 'z' ||
            code.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789") != std::string::npos)
            continue;
        auto text = row.substr(sep + 1);
        if (text.empty() || !fcitx::utf8::validate(text) ||
            std::any_of(text.begin(), text.end(), [](unsigned char c){ return c < 32 || c == 127; }))
            continue;
        auto &list = next[code];
        if (list.size() < 35 && std::find(list.begin(), list.end(), text) == list.end())
            list.push_back(text);
    }
    if (input.bad()) return;
    phrases_.swap(next);
    phraseTime_ = time;
}

bool Lexicon::learn(const std::string &raw, const std::string &word) {
    if (!learnable(raw, word) || phrases_.count(raw)) return false;
    auto &count = frequency_[raw][word];
    if (count < 1000000) ++count;
    dirty_ = true;
    return true;
}

void Lexicon::save() {
    if (!dirty_) return;
    bool ok = StandardPath::global().safeSave(PathType::Data, frequencyFile, [this](int fd) {
        std::ostringstream output;
        for (const auto &[code, counts] : frequency_)
            for (const auto &[word, count] : counts)
                output << code << '\t' << word << '\t' << count << '\n';
        const auto bytes = output.str();
        return fcitx::fs::safeWrite(fd, bytes.data(), bytes.size()) == ssize_t(bytes.size());
    });
    if (ok) dirty_ = false;
    else FCITX_WARN() << "Lianpin: could not save word frequencies";
}

Words Lexicon::favorites(const std::string &code) const {
    auto it = frequency_.find(code);
    if (it == frequency_.end()) return {};
    Words choices;
    for (const auto &[word, count] : it->second) {
        if (count >= 2) choices.push_back(word);
    }
    std::stable_sort(choices.begin(), choices.end(), [&](const auto &a, const auto &b) {
        return it->second.at(a) > it->second.at(b);
    });
    return choices;
}

std::string_view Lexicon::neighbors(char letter) {
    // Horizontal and diagonal neighbors on a QWERTY keyboard, in a-z order.
    static constexpr std::string_view nearby[] = {
        "qwsz","vghn","xdfv","serfcx","wsdr","drtgvc","ftyhbv","gyujnb","ujko",
        "huikmn","jiolm","kop","njk","bhjm","iklp","ol","wa","edft","awedxz",
        "rfgy","yhji","cfgb","qase","zsdc","tghu","asx"};
    return nearby[letter-'a'];
}

std::string Lexicon::correct(const std::string &raw, std::string *spelling) const {
    if (raw.size() < 4 || raw.size() > 24 || spellings_.count(raw) ||
        raw.find_first_not_of(letters) != std::string::npos) return {};
    float best = -1000;
    std::string result;
    auto consider = [&](const std::string &code, float bonus) {
        auto it = spellings_.find(code);
        if (it == spellings_.end()) return;
        const float score = it->second.score + bonus;
        if (score > best) {
            best = score;
            result = it->second.word;
            if (spelling) *spelling = code;
        }
    };
    for (size_t i = 0; i <= raw.size(); ++i) {
        auto edit = raw;
        edit.insert(i, 1, 'a');
        for (char c : std::string_view(letters)) {
            edit[i] = c;
            consider(edit, 0);
        }
        if (i == raw.size()) break;
        edit = raw;
        edit.erase(i, 1);
        consider(edit, i && raw[i] == raw[i-1] ? 2.0f : 0.0f);
        edit = raw;
        for (char c : neighbors(raw[i])) {
            edit[i] = c;
            consider(edit, 0.7f);
        }
        if (i + 1 < raw.size()) {
            edit = raw;
            std::swap(edit[i], edit[i+1]);
            consider(edit, 2.5f);
        }
    }
    return result;
}

// Numeric selection remains available unless the digit continues a known token.
bool Lexicon::acceptsSuffix(const std::string &raw, char next) const {
    auto code = normalized(raw) + next;
    auto it = phrases_.lower_bound(code);
    if (it != phrases_.end() && startsWith(it->first, code)) return true;
    for (size_t n=2; n<=20 && n<=code.size(); ++n)
        if (suffixes_.count(code.substr(code.size()-n))) return true;
    return false;
}

Suggestions Lexicon::suggest(const std::string &raw, const libime::PinyinContext &context) const {
    Suggestions out;
    if (auto it = phrases_.find(normalized(raw)); it != phrases_.end())
        out.preferred = it->second;
    auto learned = favorites(raw);
    out.preferred.insert(out.preferred.end(), learned.begin(), learned.end());
    if (auto it = technical_.find(raw); it != technical_.end()) out.preferred.push_back(it->second);
    if (auto text = mixed(raw); !text.empty()) out.preferred.push_back(text);
    else if (out.preferred.empty() && (endsWith(raw, "zuofangzhen") || endsWith(raw, "jinxingfangzhen")))
        out.preferred.push_back(chinese(raw, false));
    else if (out.preferred.empty() && raw.size() >= 9 && raw.find_first_not_of(letters) == std::string::npos) {
        auto repaired = repairPinyin(raw, context, false);
        if (!repaired.empty()) out.preferred.push_back(repaired);
    }
    if (out.preferred.empty()) out.correction = correct(raw);
    return out;
}
} // namespace lianpin
