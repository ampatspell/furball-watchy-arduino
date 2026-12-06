#pragma once

/* cspell:disable */

// The messages: the toy picks from them at random after the cat, the messages screen goes through them in order. Only
// messages/messages.cpp includes it; others get them with messages_get_count and messages_get_text (messages/messages.h). Only
// characters in the font (tools/font/glyphs.txt) show; others are drawn as '?'. '\n' breaks a line.
static const char *const s_messages[] = {
    "Apetīte rodas pēc spalvu kamola izvemšanas.",
    "Tevi drīz kaitinās kāds no autobusa blakussēdētājiem.",
    "Dinozaura balons nav īsts.",
    "Gaisma dažreiz spīd acīs.",
    "Kur tu esi?",
    "Kāpēc ir šādi?",
    "Stacijas pulkstenī dzīvo svīres un perons ir melna nakts.",
    "Tavā nākotnē tas vairs nebūs tavs.",
    "Es tev nekā nevaru palīdzēt.",
    "Tu proti lasīt.",
    "Mēģini vēlreiz. Vai arī nē.",
    "Tavs printeris zina, ko tu izdarīji.",
    "Man liekas, ka tev vajadzētu paskatīties uz savu muguru. Tagad.",
    "Un kas no tā visa ir pareizi?",
    "Dzīve vienkārši ir grūta.",
    "Tev vajag terapiju.",
    "Tad, kad tu nogriezīsi kāju nagus.",
    "Viņi nāk cauri sienām, viss ir slikti.",
    "Mēģini vēlreiz, nākamreiz būs labāk.",
    "Takš uzraksti vēstuli.",
    "Neņem mani vērā. Vai uzskati mani par gaišreģi. Manis nav.",
    "Ha ha",
    "Un ko tālāk?",
};
