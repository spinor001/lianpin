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

std::string Lexicon::correct(const std::string &raw) const {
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
        }
    };
    // Horizontal and diagonal neighbors on a QWERTY keyboard, in a-z order.
    static constexpr std::string_view nearby[] = {
        "qwsz","vghn","xdfv","serfcx","wsdr","drtgvc","ftyhbv","gyujnb","ujko",
        "huikmn","jiolm","kop","njk","bhjm","iklp","ol","wa","edft","awedxz",
        "rfgy","yhji","cfgb","qase","zsdc","tghu","asx"};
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
        for (char c : nearby[raw[i]-'a']) {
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
    for (const auto &term : latin) {
        std::string_view token(term.code);
        auto at = token.find(next);
        if (at != token.npos && code.size() >= at+1 &&
            std::string_view(code).substr(code.size()-at-1) == token.substr(0, at+1))
            return true;
    }
    return next == '+' && code.size() >= 3 && code.compare(code.size()-3,3,"c++")==0;
}

std::string Lexicon::chinese(const std::string &input, bool mixedContext) const {
    if (input.empty() || input.find_first_not_of(letters) != std::string::npos)
        return input;
    if (auto words = favorites(input); !words.empty()) return words.front();
    if (auto it = technical_.find(input); it != technical_.end()) return it->second;
    libime::PinyinContext part(&ime_);
    if (!part.type(input) || part.candidates().empty()) return input;
    auto result = part.sentence();
    // Inside a mixed technical expression (e.g. ROS2 中的仿真) use the
    // technical reading, without changing ordinary sentences like 工作方针.
    if (endsWith(input, "fangzhen") && endsWith(result, "方针") &&
        (mixedContext || endsWith(result, "做方针") || endsWith(result, "进行方针")))
        result.replace(result.size() - std::string_view("方针").size(), std::string::npos, "仿真");
    return result;
}

std::string Lexicon::mixed(const std::string &raw) const {
    if (raw.find('\'') != std::string::npos) return {};
    const auto code = normalized(raw);
    // A complete technical name can also be valid pinyin (cuda / 粗大).
    for (const auto &term : latin)
        if (code == term.code) return term.text;
    // Resolve overlapping tokens longest first: zai + mujoco contains "imu".
    // Avoid splitting genuine pinyin words such as "jimu" around an acronym.
    if (raw == code && spellings_.count(code)) return {};
    struct Token { size_t pos, len; const char *text; };
    std::vector<Token> tokens;
    for (const auto &term : latin) {
        const std::string_view token(term.code);
        for (auto i = code.find(token); i != code.npos; i = code.find(token, i + 1)) {
            if (token == "imu" && i > 0 && raw[i] == 'i' &&
                std::string_view("bpmdtljqxzcsr").find(code[i-1]) != code.npos) continue;
            tokens.push_back({i, token.size(), term.text});
        }
    }
    if (tokens.empty()) return {};
    std::stable_sort(tokens.begin(), tokens.end(),
                     [](auto a, auto b) { return a.len > b.len; });
    std::map<size_t,Token> selected;
    for (auto token : tokens) {
        auto next = selected.lower_bound(token.pos);
        if (next != selected.end() && next->first < token.pos + token.len) continue;
        if (next != selected.begin()) {
            auto prev = std::prev(next)->second;
            if (prev.pos + prev.len > token.pos) continue;
        }
        selected.emplace(token.pos, token);
    }
    std::string output;
    size_t start = 0;
    for (auto &[i, token] : selected) {
        output += chinese(raw.substr(start, i - start), true);
        output += token.text;
        start = i + token.len;
    }
    return output + chinese(raw.substr(start), true);
}

Suggestions Lexicon::suggest(const std::string &raw) const {
    Suggestions out;
    if (auto it = phrases_.find(normalized(raw)); it != phrases_.end())
        out.preferred = it->second;
    auto learned = favorites(raw);
    out.preferred.insert(out.preferred.end(), learned.begin(), learned.end());
    if (auto it = technical_.find(raw); it != technical_.end()) out.preferred.push_back(it->second);
    if (auto text = mixed(raw); !text.empty()) out.preferred.push_back(text);
    else if (out.preferred.empty() && (endsWith(raw, "zuofangzhen") || endsWith(raw, "jinxingfangzhen")))
        out.preferred.push_back(chinese(raw, false));
    if (out.preferred.empty()) out.correction = correct(raw);
    return out;
}
} // namespace lianpin
