#pragma once
#include <stdint.h>
typedef struct { const char *artist, *title, *label, *kind; uint8_t length, rate, wave; uint16_t cutoff; uint8_t resonance, env, decay; const uint8_t (*steps)[2]; } AcidSong;
static const uint8_t song_00[][2] = {{43,5}, {43,2}, {43,2}, {43,1}, {43,0}, {31,1}, {43,1}, {43,0}, {46,1}, {46,0}, {34,1}, {34,2}, {34,1}, {46,1}, {46,0}, {34,1}};
static const uint8_t song_01[][2] = {{59,13}, {35,1}, {36,5}, {48,5}, {36,1}, {51,5}, {39,1}, {48,5}};
static const uint8_t song_02[][2] = {{43,9}, {55,1}, {43,9}, {43,9}, {43,1}, {43,1}, {47,1}, {43,1}, {47,1}, {43,13}, {43,1}, {47,1}, {43,13}, {43,9}, {43,1}, {47,1}};
static const uint8_t song_03[][2] = {{31,1}, {58,1}, {43,9}, {53,1}, {39,13}, {25,5}, {25,13}, {37,5}, {51,9}, {27,1}, {53,9}, {55,13}, {32,1}, {31,9}, {24,9}, {43,1}};
static const uint8_t song_04[][2] = {{45,1}, {45,0}, {45,1}, {57,1}, {45,5}, {45,1}, {45,1}, {45,0}, {45,1}, {45,1}, {57,1}, {45,1}, {45,4}, {45,1}, {45,1}, {45,0}};
static const uint8_t song_05[][2] = {{39,1}, {39,2}, {42,5}, {40,1}, {40,2}, {40,2}, {43,5}, {43,2}, {43,2}, {48,1}, {48,2}, {47,1}, {38,1}, {38,2}, {39,1}, {39,2}};
static const uint8_t song_06[][2] = {{33,13}, {33,9}, {33,1}, {33,9}, {50,9}, {50,1}, {52,9}, {52,1}, {52,1}, {55,13}, {55,1}, {50,1}};
static const uint8_t song_07[][2] = {{41,2}, {42,9}, {42,1}, {42,1}, {54,9}, {37,1}, {54,5}, {53,5}};
static const uint8_t song_08[][2] = {{51,1}, {50,1}, {49,1}, {50,1}, {52,9}, {40,9}, {40,1}, {51,9}, {37,9}, {51,1}};
static const uint8_t song_09[][2] = {{38,13}, {38,5}, {37,5}, {38,5}, {43,5}, {38,5}, {50,5}, {38,5}, {49,5}, {38,5}, {53,5}, {38,5}, {45,5}, {49,5}, {50,5}, {49,5}};
static const uint8_t song_10[][2] = {{34,9}, {34,1}, {46,9}, {46,1}, {29,9}, {29,1}, {41,9}, {41,1}, {44,9}, {44,1}, {41,1}, {44,9}, {44,1}, {41,1}, {46,9}, {46,1}, {34,9}, {34,1}, {46,9}, {46,1}, {34,9}, {34,1}, {38,9}, {38,1}, {39,9}, {39,1}, {40,9}, {40,1}, {41,9}, {41,1}, {29,9}, {29,9}};
static const uint8_t song_11[][2] = {{36,1}, {49,9}, {36,9}, {36,1}, {52,9}, {40,9}, {40,1}, {39,1}, {51,9}, {49,9}, {39,1}, {39,1}, {39,1}, {39,1}, {40,1}, {36,1}, {37,1}, {37,1}, {36,1}, {24,1}, {49,1}, {36,1}, {54,1}, {24,1}, {42,1}, {36,1}, {37,1}, {37,1}, {36,1}, {36,1}, {37,1}, {37,1}};
static const uint8_t song_12[][2] = {{36,0}, {45,9}, {45,9}, {45,1}, {36,0}, {36,0}, {36,5}, {36,0}, {45,1}, {36,0}, {45,1}, {36,0}, {45,1}, {50,1}, {52,5}, {55,1}, {36,0}, {43,5}, {36,0}, {46,1}, {36,0}, {36,0}, {36,0}, {46,1}, {36,0}, {58,9}, {58,1}, {58,1}, {44,1}, {36,0}, {58,1}, {36,0}};
static const uint8_t song_13[][2] = {{24,1}, {48,1}, {48,13}, {24,5}, {48,9}, {48,13}, {24,1}, {48,1}, {48,9}, {48,1}, {48,1}, {48,1}, {48,5}, {24,1}, {48,5}, {48,1}};
static const uint8_t song_14[][2] = {{36,1}, {36,5}, {36,2}, {36,1}, {36,5}, {36,2}, {36,1}, {36,1}, {36,1}, {36,1}, {36,1}, {36,1}, {36,1}, {36,1}, {36,1}, {36,1}};
static const uint8_t song_15[][2] = {{36,0}, {36,0}, {58,5}, {58,0}, {58,1}, {58,5}, {58,0}, {58,1}, {59,5}, {59,0}, {59,1}, {56,5}, {56,0}, {56,1}, {56,5}, {56,0}};
static const uint8_t song_16[][2] = {{59,1}, {59,0}, {71,1}, {71,0}, {71,1}, {71,0}, {59,1}, {71,1}, {71,0}, {71,0}, {71,1}, {71,0}, {71,1}, {71,0}, {59,1}, {71,1}};
static const uint8_t song_17[][2] = {{45,1}, {45,1}, {45,1}, {45,1}, {40,1}, {40,1}, {43,1}, {43,1}, {45,1}, {45,1}, {45,1}, {45,1}, {40,1}, {40,1}, {43,1}, {43,1}};
static const uint8_t song_18[][2] = {{44,1}, {32,1}, {39,1}, {32,1}, {56,1}, {32,1}, {39,1}, {32,1}, {32,1}, {39,1}, {32,1}, {44,1}, {32,1}, {44,1}, {32,1}, {32,1}};
static const uint8_t song_19[][2] = {{38,9}, {43,1}, {38,1}, {38,0}, {48,9}, {50,1}, {44,9}, {43,1}, {41,9}, {38,1}, {36,1}, {36,0}, {38,9}, {43,1}, {43,2}, {45,1}};
static const uint8_t song_20[][2] = {{37,5}, {37,0}, {49,1}, {49,0}, {49,1}, {49,2}, {49,0}, {49,1}, {49,0}, {49,1}, {49,2}, {49,0}, {37,5}, {37,0}, {49,1}, {49,0}};
static const uint8_t song_21[][2] = {{36,13}, {48,1}, {48,1}, {48,1}, {46,1}, {48,1}, {48,2}, {48,1}, {36,13}, {48,1}, {48,1}, {48,1}, {46,1}, {48,5}, {48,2}, {48,5}};
static const uint8_t song_22[][2] = {{41,1}, {41,0}, {41,1}, {41,1}, {41,1}, {41,0}, {41,1}, {41,1}, {36,1}, {36,0}, {36,1}, {36,1}, {36,1}, {36,0}, {36,1}, {36,1}};
static const uint8_t song_23[][2] = {{31,5}, {31,0}, {31,0}, {22,1}, {22,0}, {22,0}, {29,5}, {29,0}, {29,0}, {29,0}, {31,5}, {31,0}, {28,5}, {28,0}, {29,5}, {29,0}};
static const uint8_t song_24[][2] = {{28,1}, {28,1}, {28,1}, {28,0}, {28,1}, {28,0}, {28,1}, {35,5}, {35,0}, {35,5}, {35,0}, {35,5}, {35,1}, {35,0}, {35,5}, {35,1}};
static const uint8_t song_25[][2] = {{35,1}, {35,0}, {35,0}, {35,1}, {35,1}, {35,0}, {35,1}, {35,0}, {35,0}, {30,1}, {30,0}, {30,0}, {30,1}, {30,0}, {30,0}, {28,1}};
static const uint8_t song_26[][2] = {{36,5}, {36,2}, {36,0}, {36,5}, {36,2}, {36,2}, {36,0}, {36,0}, {36,0}, {36,1}, {36,0}, {38,1}, {39,1}, {39,2}, {39,2}, {39,0}};
static const uint8_t song_27[][2] = {{34,1}, {34,1}, {34,1}, {34,1}, {34,1}, {34,2}, {34,1}, {44,1}, {44,2}, {44,1}, {44,1}, {44,1}, {44,1}, {44,2}, {44,1}, {44,1}};
static const uint8_t song_28[][2] = {{47,1}, {47,1}, {47,1}, {47,1}, {47,1}, {47,2}, {47,1}, {47,1}, {47,1}, {47,1}, {47,1}, {47,1}, {47,1}, {47,2}, {50,1}, {50,1}};
static const uint8_t song_29[][2] = {{43,1}, {43,2}, {43,2}, {43,2}, {43,1}, {43,2}, {43,2}, {43,2}, {43,1}, {43,2}, {43,2}, {43,2}, {44,1}, {44,2}, {41,1}, {41,2}};
static const uint8_t song_30[][2] = {{48,13}, {48,13}, {48,5}, {50,5}, {50,13}, {50,5}, {50,13}, {45,13}, {45,9}, {45,9}, {48,13}, {48,9}, {48,9}, {50,13}, {50,9}, {50,9}};
static const AcidSong acid_songs[] = {
    {"", "Confusion - Blade Theme", "Confusion - Blade Theme", "303", 16, 2, 1, 530, 70, 43, 23, song_00},
    {"Phuture", "Acid Tracks", "Phuture - Acid Tracks", "303", 8, 2, 0, 400, 82, 47, 19, song_01},
    {"Josh Wink", "Higher State of Consciousness", "Josh Wink - Higher State of Consciousness", "303", 16, 2, 1, 680, 86, 56, 17, song_02},
    {"Daft Punk", "Da Funk", "Daft Punk - Da Funk", "303", 16, 2, 0, 710, 72, 48, 25, song_03},
    {"DJ Misjah & DJ Tim", "Access", "DJ Misjah & DJ Tim - Access", "303", 16, 2, 1, 580, 95, 58, 18, song_04},
    {"Fast Eddie", "Acid Thunder", "Fast Eddie - Acid Thunder", "303", 16, 2, 0, 476, 79, 42, 19, song_05},
    {"Hardfloor", "Funalogue (excerpt)", "Hardfloor - Funalogue (excerpt)", "303", 12, 4, 0, 690, 88, 49, 26, song_06},
    {"The Prodigy", "Claustrophobic Sting", "The Prodigy - Claustrophobic Sting", "303", 8, 2, 0, 440, 87, 56, 16, song_07},
    {"Josh Wink", "Are You There?", "Josh Wink - Are You There?", "303", 10, 2, 0, 530, 83, 48, 23, song_08},
    {"Fatboy Slim", "Everybody Needs a 303", "Fatboy Slim - Everybody Needs a 303", "303", 16, 2, 1, 530, 70, 43, 23, song_09},
    {"Cut & Paste", "Forget It", "Cut & Paste - Forget It", "303", 32, 2, 0, 530, 70, 43, 23, song_10},
    {"Aldo Bender", "Acid Enlightenment", "Aldo Bender - Acid Enlightenment", "303", 32, 2, 0, 530, 70, 43, 23, song_11},
    {"Public Energy", "Three O Three", "Public Energy - Three O Three", "303 aprox.", 32, 2, 0, 530, 70, 43, 23, song_12},
    {"Edge of Motion", "Set Up 707", "Edge of Motion - Set Up 707", "303", 16, 2, 0, 530, 70, 43, 23, song_13},
    {"Emmanuel Top", "Acid Phase", "Emmanuel Top - Acid Phase", "303", 16, 2, 0, 504, 88, 37, 18, song_14},
    {"The KLF", "What Time Is Love?", "The KLF - What Time Is Love?", "Adapt. MIDI", 16, 2, 0, 590, 67, 40, 22, song_15},
    {"Faithless", "Insomnia (Donatis mix)", "Faithless - Insomnia (Donatis mix)", "Adapt. MIDI", 16, 2, 0, 590, 67, 40, 22, song_16},
    {"Donna Summer", "I Feel Love", "Donna Summer - I Feel Love", "Adapt. MIDI", 16, 2, 0, 590, 67, 40, 22, song_17},
    {"Aaliyah", "Try Again", "Aaliyah - Try Again", "Adapt. MIDI", 16, 2, 0, 590, 67, 40, 22, song_18},
    {"808 State", "Pacific 202", "808 State - Pacific 202", "Adapt. MIDI", 16, 2, 0, 590, 67, 40, 22, song_19},
    {"The Prodigy", "One Love", "The Prodigy - One Love", "Adapt. MIDI", 16, 2, 0, 590, 67, 40, 22, song_20},
    {"The Prodigy", "No Good (Start the Dance)", "The Prodigy - No Good (Start the Dance)", "Adapt. MIDI", 16, 2, 0, 590, 67, 40, 22, song_21},
    {"New Order", "Blue Monday", "New Order - Blue Monday", "Adapt. MIDI", 16, 2, 0, 590, 67, 40, 22, song_22},
    {"The Shamen", "Boss Drum", "The Shamen - Boss Drum", "Adapt. MIDI", 16, 2, 0, 590, 67, 40, 22, song_23},
    {"The Shamen", "Ebeneezer Goode", "The Shamen - Ebeneezer Goode", "Adapt. MIDI", 16, 2, 0, 590, 67, 40, 22, song_24},
    {"Inner City", "Good Life", "Inner City - Good Life", "Adapt. MIDI", 16, 2, 0, 590, 67, 40, 22, song_25},
    {"Technotronic", "Pump Up the Jam", "Technotronic - Pump Up the Jam", "Adapt. MIDI", 16, 2, 0, 590, 67, 40, 22, song_26},
    {"Faithless", "God Is a DJ", "Faithless - God Is a DJ", "Adapt. MIDI", 16, 2, 0, 590, 67, 40, 22, song_27},
    {"Darude", "Sandstorm", "Darude - Sandstorm", "Adapt. MIDI", 16, 2, 0, 590, 67, 40, 22, song_28},
    {"2 Unlimited", "Twilight Zone", "2 Unlimited - Twilight Zone", "Adapt. MIDI", 16, 2, 0, 590, 67, 40, 22, song_29},
    {"Michael Jackson", "Wanna Be Startin' Somethin'", "Michael Jackson - Wanna Be Startin' Somethin'", "Adapt. 303", 16, 2, 0, 530, 70, 43, 23, song_30},
};
enum { AC_SONG_COUNT = sizeof(acid_songs) / sizeof(acid_songs[0]) };
