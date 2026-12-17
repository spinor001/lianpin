#pragma once
#include <libime/pinyin/pinyinime.h>
#include <libime/pinyin/pinyincontext.h>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace lianpin {
using Words = std::vector<std::string>;

struct Suggestions {
    Words preferred, fallback;
    std::string correction;
};

class Lexicon {
public:
    explicit Lexicon(libime::PinyinIME &ime);
    void refreshPhrases();
    Words completeEnglish(const std::string &prefix, const std::string &previous) const;
    std::string learnEnglish(const std::string &word, const std::string &previous);
    void link(const std::string &previous, const std::string &word);
    Words predictions(const std::string &previous) const;
    bool acceptsSuffix(const std::string &raw, char next) const;
    Suggestions suggest(const std::string &raw, const libime::PinyinContext &context) const;
    bool learn(const std::string &raw, const std::string &word);
    void save();

private:
    struct Match { std::string word; float score; };
    using Counts = std::map<std::string, unsigned>;
    std::string correct(const std::string &raw, std::string *spelling = nullptr) const;
    std::string repairPinyin(const std::string &input, const libime::PinyinContext &part,
                             bool mixedContext) const;
    static std::string_view neighbors(char letter);
    void initMixed();
    std::string mixed(const std::string &raw) const;
    std::string chinese(const std::string &input, bool mixedContext) const;
    Words favorites(const std::string &code) const;
    libime::PinyinIME &ime_;
    std::unordered_map<std::string, Match> spellings_;
    std::unordered_set<std::string> syllables_;
    std::unordered_map<std::string, unsigned> english_;
    std::map<std::string, unsigned> completions_;
    std::unordered_map<std::string, std::string> latin_, typos_;
    std::unordered_set<std::string> suffixes_;
    std::map<std::string, std::string> technical_;
    std::map<std::string, Words> phrases_;
    using Table = std::map<std::string, Counts>;
    Table frequency_, memory_, imported_;
    Counts combined(const std::string &key, const Table &local) const;
    std::optional<std::filesystem::file_time_type> phraseTime_;
    bool dirty_ = false;
};
} // namespace lianpin
