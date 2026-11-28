// Interface text in files that must build without the translator (their
// tests: pacing, controls, force feedback). TXR("...") marks the text for
// scripts/extract_strings.py and translates it at run time once the game has
// set `translate` (app/i18n.h tr); until then it is the English itself.
// TXN("...") marks text that is kept in English and translated later.
#pragma once

namespace app::i18n {
inline const char *(*translate)(const char *) = nullptr;
inline const char *tx(const char *english) { return translate ? translate(english) : english; }
} // namespace app::i18n

#define TXR(text) ::app::i18n::tx(text)
// TXN("...") only marks the text: it stays English (for the log), and the
// interface translates it where it shows it, TX(text) on the same words.
#define TXN(text) text
