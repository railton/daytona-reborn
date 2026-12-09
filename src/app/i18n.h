// Interface languages (English, French, Portuguese; Spanish, Chinese,
// Japanese and Arabic listed for their translations). English is the source
// and the key: TX("Fullscreen") gives the current language's text from
// lang/<code>.po next to the game, else the English itself. A "##id"
// suffix (ImGui) is kept as is. Arabic is shaped (joined letter forms) and laid out right to left
// when its file is loaded, since ImGui draws neither.
#pragma once

#include <string>
#include <vector>

namespace app::i18n {

struct Language {
    const char *code; // "en", "fr", ...
    const char *name; // in its own script: "Français", "English", ...
};
const std::vector<Language> &languages();

// The language in use ("en", "fr", ...). set() loads its file; English
// needs none, and an unknown code means English.
const std::string &current();
void set(const std::string &code);
// A language's PO text built into the program, used over any lang/<code>.po
// near it (the Daytona Builder is a single file; a lang/ folder beside it may
// be another program's, older).
void embed(const char *code, const char *po_text);
// Whether `code` can be shown: English, or a lang/<code>.po next to the game.
bool available(const char *code);
// The system's preferred language among ours, else English (the first run).
std::string system_default();

// The text in the current language (stable pointer, valid until set()).
const char *tr(const char *english);

// The fonts the languages need, merged into the default font: CJK and
// Arabic glyphs (Windows: the system's own fonts). Call once, before the
// font atlas is built.
void add_fonts();

// For tests: Arabic shaping and right-to-left order of one line (UTF-8).
std::string shape_arabic(const std::string &logical);
// For tests: parse a PO file's text into msgid -> msgstr pairs.
std::vector<std::pair<std::string, std::string>> parse_po(const std::string &text);

} // namespace app::i18n

#define TX(text) ::app::i18n::tr(text)
