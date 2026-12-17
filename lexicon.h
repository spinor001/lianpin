#pragma once
#include <libime/pinyin/pinyinime.h>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace lianpin {
using Words = std::vector<std::string>;

struct Suggestions {
    Words preferred;
    std::string correction;
};

class Lexicon {
public:
    explicit Lexicon(libime::PinyinIME &ime);
    void refreshPhrases();
    bool acceptsSuffix(const std::string &raw, char next) const;
    Suggestions suggest(const std::string &raw) const;
    bool learn(const std::string &raw, const std::string &word);
    void save();

private:
    struct Match { std::string word; float score; };
    using Counts = std::map<std::string, unsigned>;
    std::string correct(const std::string &raw) const;
    std::string mixed(const std::string &raw) const;
    std::string chinese(const std::string &input, bool mixedContext) const;
    Words favorites(const std::string &code) const;
    libime::PinyinIME &ime_;
    std::unordered_map<std::string, Match> spellings_;
    std::map<std::string, std::string> technical_;
    std::map<std::string, Words> phrases_;
    std::map<std::string, Counts> frequency_;
    std::optional<std::filesystem::file_time_type> phraseTime_;
    bool dirty_ = false;
};
} // namespace lianpin
