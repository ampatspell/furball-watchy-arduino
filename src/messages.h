#pragma once

// The messages: the toy picks from them at random after the cat, the messages screen goes through them in order. Only
// messages/messages.cpp includes it; others get them with messages_get_count and messages_get_text (messages/messages.h). Only
// characters in the font (tools/font/glyphs.txt) show; others are drawn as '?'. '\n' breaks a line.
static const char *const s_messages[] = {
    "Pēc zālēm tu vienmēr dabūsi pieniņu ❤",
    "Apetīte rodas pēc spalvu kamola izvemšanas",
    "Tevi drīz kaitinās kāds no autobusa blakussēdētājiem",
    "Dinozaura balons nav īsts",
};
