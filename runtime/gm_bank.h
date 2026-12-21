// Original synthesis parameters. Program numbers are zero-based MIDI bytes.
#ifndef SUNLESS_GM_BANK_H
#define SUNLESS_GM_BANK_H
enum { Sine, Triangle, Piano, Organ, Reed, Saw, Pulse, Brass, Bell, WaveCount };
typedef struct {
    unsigned wave,attack_ms,decay_ms,sustain,release_ms;
    unsigned partial_ratio,partial_mix,noise; // percentages
} Patch;
static const Patch programs[]={
    {Piano, 2, 1700, 0, 170, 301, 19, 2}, // 0 Grand piano
    {Piano, 2, 1350, 0, 128, 400, 30, 3}, // 1 Bright piano
    {Piano, 3, 1820, 0, 150, 201, 34, 1}, // 2 Electric grand
    {Piano, 1, 1010, 0, 108, 101, 45, 4}, // 3 Honky tonk
    {Sine, 3, 1500, 0, 240, 500, 21, 0}, // 4 Electric piano 1
    {Sine, 2, 1950, 0, 260, 702, 35, 0}, // 5 Electric piano 2
    {Saw, 1, 760, 0, 90, 200, 30, 6}, // 6 Harpsichord
    {Pulse, 1, 470, 0, 62, 301, 35, 9}, // 7 Clavinet
    {Sine, 2, 980, 0, 305, 401, 31, 1}, // 8 Celesta
    {Sine, 1, 1290, 0, 520, 267, 46, 2}, // 9 Glockenspiel
    {Sine, 1, 735, 0, 226, 604, 37, 2}, // 10 Music box
    {Sine, 6, 2600, 0, 630, 400, 24, 0}, // 11 Vibraphone
    {Sine, 2, 495, 0, 112, 400, 33, 4}, // 12 Marimba
    {Triangle, 1, 215, 0, 60, 300, 41, 6}, // 13 Xylophone
    {Bell, 2, 2900, 0, 810, 274, 49, 1}, // 14 Tubular bells
    {Piano, 1, 1140, 0, 167, 501, 30, 5}, // 15 Dulcimer
    {Organ, 7, 110, 88, 43, 200, 18, 0}, // 16 Drawbar organ
    {Organ, 1, 85, 71, 50, 400, 44, 2}, // 17 Percussive organ
    {Reed, 4, 120, 90, 68, 200, 37, 0}, // 18 Rock organ
    {Organ, 42, 310, 96, 320, 300, 27, 2}, // 19 Church organ
    {Reed, 26, 180, 81, 110, 201, 18, 4}, // 20 Reed organ
    {Reed, 17, 200, 87, 85, 101, 39, 5}, // 21 Accordion
    {Reed, 13, 145, 79, 78, 300, 26, 8}, // 22 Harmonica
    {Saw, 12, 96, 80, 67, 201, 36, 4}, // 23 Tango accordion
    {Triangle, 3, 924, 0, 112, 201, 23, 5}, // 24 Nylon guitar
    {Piano, 1, 1190, 0, 119, 402, 32, 9}, // 25 Steel guitar
    {Triangle, 5, 810, 0, 93, 200, 13, 1}, // 26 Jazz guitar
    {Piano, 2, 1120, 0, 174, 300, 24, 2}, // 27 Clean guitar
    {Pulse, 1, 137, 0, 45, 200, 12, 10}, // 28 Muted guitar
    {Saw, 4, 620, 40, 127, 201, 36, 3}, // 29 Overdrive guitar
    {Pulse, 3, 730, 58, 133, 301, 41, 5}, // 30 Distortion guitar
    {Sine, 3, 1050, 0, 223, 300, 70, 1}, // 31 Guitar harmonics
    {Triangle, 4, 805, 0, 132, 200, 17, 6}, // 32 Acoustic bass
    {Sine, 3, 956, 0, 75, 200, 38, 3}, // 33 Finger bass
    {Triangle, 1, 824, 0, 84, 300, 32, 8}, // 34 Pick bass
    {Sine, 17, 1100, 11, 158, 200, 29, 1}, // 35 Fretless bass
    {Pulse, 1, 452, 0, 64, 400, 30, 13}, // 36 Slap bass 1
    {Reed, 1, 612, 0, 79, 300, 25, 15}, // 37 Slap bass 2
    {Saw, 4, 290, 43, 103, 200, 20, 0}, // 38 Synth bass 1
    {Pulse, 6, 411, 51, 130, 201, 33, 0}, // 39 Synth bass 2
    {Saw, 41, 268, 78, 135, 201, 18, 4}, // 40 Violin
    {Saw, 52, 330, 76, 161, 300, 13, 4}, // 41 Viola
    {Reed, 57, 370, 81, 192, 200, 22, 5}, // 42 Cello
    {Triangle, 62, 428, 72, 213, 300, 25, 6}, // 43 Contrabass
    {Saw, 32, 205, 70, 152, 103, 43, 3}, // 44 Tremolo strings
    {Triangle, 1, 278, 0, 103, 300, 31, 7}, // 45 Pizzicato
    {Sine, 3, 1490, 0, 292, 201, 31, 3}, // 46 Harp
    {Sine, 2, 790, 0, 203, 151, 37, 22}, // 47 Timpani
    {Saw, 63, 440, 83, 263, 101, 35, 2}, // 48 String ensemble 1
    {Saw, 127, 520, 86, 378, 101, 45, 2}, // 49 String ensemble 2
    {Reed, 51, 270, 82, 304, 201, 41, 0}, // 50 Synth strings 1
    {Pulse, 82, 317, 80, 433, 101, 37, 0}, // 51 Synth strings 2
    {Organ, 104, 410, 79, 387, 300, 31, 4}, // 52 Choir Aahs
    {Sine, 86, 370, 91, 318, 200, 14, 5}, // 53 Voice Oohs
    {Organ, 74, 245, 75, 366, 401, 32, 1}, // 54 Synth voice
    {Saw, 1, 450, 0, 146, 200, 44, 12}, // 55 Orchestra hit
    {Brass, 15, 144, 78, 76, 300, 25, 4}, // 56 Trumpet
    {Brass, 26, 210, 84, 121, 200, 23, 5}, // 57 Trombone
    {Brass, 42, 302, 76, 136, 200, 12, 6}, // 58 Tuba
    {Pulse, 9, 114, 66, 64, 500, 34, 4}, // 59 Muted trumpet
    {Triangle, 55, 300, 82, 187, 300, 17, 3}, // 60 French horn
    {Brass, 21, 254, 85, 164, 101, 42, 4}, // 61 Brass section
    {Saw, 13, 154, 73, 97, 200, 41, 0}, // 62 Synth brass 1
    {Pulse, 19, 248, 69, 162, 300, 37, 0}, // 63 Synth brass 2
    {Reed, 14, 175, 78, 99, 200, 28, 6}, // 64 Soprano sax
    {Reed, 19, 215, 80, 122, 300, 24, 7}, // 65 Alto sax
    {Reed, 23, 267, 77, 136, 201, 35, 8}, // 66 Tenor sax
    {Reed, 31, 304, 75, 169, 400, 18, 10}, // 67 Baritone sax
    {Pulse, 23, 202, 86, 104, 300, 36, 4}, // 68 Oboe
    {Reed, 32, 233, 83, 130, 300, 19, 4}, // 69 English horn
    {Pulse, 36, 315, 74, 162, 200, 18, 7}, // 70 Bassoon
    {Triangle, 21, 216, 85, 101, 300, 36, 3}, // 71 Clarinet
    {Sine, 9, 200, 87, 88, 200, 9, 9}, // 72 Piccolo
    {Sine, 32, 233, 90, 130, 200, 13, 12}, // 73 Flute
    {Triangle, 18, 204, 84, 92, 300, 15, 6}, // 74 Recorder
    {Sine, 25, 340, 66, 155, 201, 18, 19}, // 75 Pan flute
    {Sine, 59, 585, 47, 242, 300, 7, 31}, // 76 Blown bottle
    {Triangle, 49, 475, 57, 222, 201, 13, 26}, // 77 Shakuhachi
    {Sine, 15, 140, 95, 76, 200, 4, 3}, // 78 Whistle
    {Sine, 24, 280, 86, 106, 300, 6, 4}, // 79 Ocarina
    {Pulse, 2, 150, 90, 73, 300, 11, 0}, // 80 Square lead
    {Saw, 2, 160, 91, 82, 200, 12, 0}, // 81 Saw lead
    {Organ, 9, 264, 86, 152, 400, 30, 1}, // 82 Calliope
    {Triangle, 3, 155, 69, 115, 500, 23, 20}, // 83 Chiff lead
    {Saw, 1, 420, 43, 133, 502, 36, 4}, // 84 Charang
    {Organ, 34, 340, 81, 213, 201, 27, 3}, // 85 Voice lead
    {Saw, 5, 310, 85, 165, 150, 48, 0}, // 86 Fifths
    {Pulse, 3, 266, 73, 122, 200, 45, 0}, // 87 Bass and lead
    {Bell, 64, 1110, 46, 514, 301, 25, 1}, // 88 New age
    {Triangle, 173, 510, 89, 637, 101, 31, 0}, // 89 Warm pad
    {Saw, 69, 367, 79, 386, 201, 33, 0}, // 90 Polysynth
    {Organ, 133, 533, 84, 632, 301, 28, 4}, // 91 Choir pad
    {Reed, 142, 590, 76, 481, 101, 39, 7}, // 92 Bowed pad
    {Bell, 107, 940, 65, 598, 237, 44, 1}, // 93 Metallic pad
    {Sine, 138, 740, 85, 722, 401, 22, 3}, // 94 Halo
    {Saw, 210, 840, 67, 825, 102, 37, 6}, // 95 Sweep
    {Bell, 4, 634, 0, 470, 602, 31, 27}, // 96 Rain
    {Organ, 92, 1460, 55, 716, 150, 43, 7}, // 97 Soundtrack
    {Bell, 3, 1720, 0, 672, 504, 42, 0}, // 98 Crystal
    {Triangle, 120, 1280, 70, 631, 301, 19, 12}, // 99 Atmosphere
    {Saw, 17, 760, 58, 381, 600, 38, 1}, // 100 Brightness
    {Reed, 76, 880, 31, 497, 137, 46, 23}, // 101 Goblins
    {Bell, 11, 1720, 13, 605, 103, 48, 6}, // 102 Echoes
    {Pulse, 105, 1020, 61, 512, 172, 42, 8}, // 103 Sci-fi
    {Saw, 2, 983, 0, 215, 301, 40, 8}, // 104 Sitar
    {Pulse, 1, 329, 0, 68, 200, 34, 9}, // 105 Banjo
    {Reed, 1, 435, 0, 89, 400, 32, 15}, // 106 Shamisen
    {Piano, 2, 806, 0, 169, 301, 39, 7}, // 107 Koto
    {Sine, 2, 438, 0, 175, 502, 27, 6}, // 108 Kalimba
    {Saw, 31, 200, 90, 124, 101, 47, 6}, // 109 Bagpipe
    {Saw, 15, 271, 80, 118, 201, 25, 8}, // 110 Fiddle
    {Pulse, 16, 223, 83, 128, 401, 29, 10}, // 111 Shanai
    {Bell, 1, 680, 0, 314, 611, 38, 2}, // 112 Tinkle bell
    {Bell, 1, 264, 0, 125, 156, 44, 4}, // 113 Agogo
    {Sine, 2, 524, 0, 155, 202, 42, 8}, // 114 Steel drums
    {Triangle, 1, 94, 0, 45, 301, 29, 11}, // 115 Woodblock
    {Sine, 1, 582, 0, 203, 147, 40, 28}, // 116 Taiko
    {Sine, 2, 397, 0, 127, 181, 29, 15}, // 117 Melodic tom
    {Triangle, 1, 337, 0, 142, 250, 42, 3}, // 118 Synth drum
    {Bell, 320, 218, 0, 108, 587, 35, 84}, // 119 Reverse cymbal
    {Reed, 7, 232, 0, 79, 403, 25, 73}, // 120 Fret noise
    {Sine, 68, 410, 36, 186, 200, 12, 89}, // 121 Breath
    {Sine, 342, 1260, 37, 713, 101, 35, 98}, // 122 Seashore
    {Sine, 3, 213, 0, 92, 604, 70, 12}, // 123 Bird tweet
    {Pulse, 2, 115, 94, 42, 129, 48, 0}, // 124 Telephone
    {Pulse, 35, 471, 68, 184, 102, 46, 75}, // 125 Helicopter
    {Triangle, 91, 720, 58, 362, 301, 28, 99}, // 126 Applause
    {Sine, 1, 245, 0, 94, 151, 45, 94}, // 127 Gunshot
};
typedef struct {
    unsigned hz,duration_ms,sweep,noise,group;
} Drum;
static const Drum kit[]={
    {51, 340, 145, 8, 0}, // 35 Acoustic bass drum
    {61, 255, 195, 12, 0}, // 36 Bass drum 1
    {490, 77, 10, 34, 0}, // 37 Side stick
    {175, 210, 28, 68, 0}, // 38 Acoustic snare
    {1020, 152, 0, 94, 0}, // 39 Hand clap
    {207, 176, 45, 56, 0}, // 40 Electric snare
    {83, 410, 24, 11, 0}, // 41 Low floor tom
    {3940, 63, 0, 87, 1}, // 42 Closed hi-hat
    {98, 382, 25, 12, 0}, // 43 High floor tom
    {3450, 106, 0, 81, 1}, // 44 Pedal hi-hat
    {117, 363, 24, 13, 0}, // 45 Low tom
    {4160, 433, 0, 85, 1}, // 46 Open hi-hat
    {139, 335, 25, 12, 0}, // 47 Low-mid tom
    {165, 309, 25, 12, 0}, // 48 Hi-mid tom
    {2110, 970, 0, 74, 0}, // 49 Crash cymbal 1
    {196, 271, 26, 14, 0}, // 50 High tom
    {2660, 833, 0, 54, 0}, // 51 Ride cymbal 1
    {1640, 784, 0, 76, 0}, // 52 Chinese cymbal
    {1150, 575, 0, 24, 0}, // 53 Ride bell
    {3570, 196, 0, 77, 0}, // 54 Tambourine
    {3260, 498, 0, 79, 0}, // 55 Splash cymbal
    {562, 262, 0, 7, 0}, // 56 Cowbell
    {2310, 1130, 0, 71, 0}, // 57 Crash cymbal 2
    {734, 436, 5, 64, 0}, // 58 Vibraslap
    {2840, 924, 0, 58, 0}, // 59 Ride cymbal 2
    {402, 140, 18, 12, 0}, // 60 High bongo
    {309, 193, 19, 13, 0}, // 61 Low bongo
    {336, 85, 18, 23, 2}, // 62 Mute high conga
    {285, 267, 21, 10, 2}, // 63 Open high conga
    {211, 312, 19, 12, 0}, // 64 Low conga
    {367, 239, 12, 24, 0}, // 65 High timbale
    {263, 302, 12, 21, 0}, // 66 Low timbale
    {880, 202, 0, 5, 0}, // 67 High agogo
    {660, 246, 0, 6, 0}, // 68 Low agogo
    {2410, 131, 0, 91, 0}, // 69 Cabasa
    {3110, 92, 0, 96, 0}, // 70 Maracas
    {1920, 172, 4, 5, 3}, // 71 Short whistle
    {1710, 533, 3, 6, 3}, // 72 Long whistle
    {1130, 147, 0, 82, 4}, // 73 Short guiro
    {996, 468, 0, 86, 4}, // 74 Long guiro
    {1730, 78, 7, 8, 0}, // 75 Claves
    {917, 108, 7, 11, 0}, // 76 High wood block
    {703, 128, 8, 12, 0}, // 77 Low wood block
    {481, 156, 78, 9, 5}, // 78 Mute cuica
    {382, 345, 94, 8, 5}, // 79 Open cuica
    {3100, 135, 0, 6, 6}, // 80 Mute triangle
    {3100, 1250, 0, 6, 6}, // 81 Open triangle
};
_Static_assert(sizeof programs/sizeof *programs==128,"GM1 programs");
_Static_assert(sizeof kit/sizeof *kit==47,"GM1 percussion");
#endif
