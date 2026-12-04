#pragma once
// Room Labs — garde des notes (audit 04/12/2026)
//  * pédale de sustain (CC64) : un Note Off reçu pédale enfoncée est différé jusqu'au relâchement de la pédale ;
//  * arrêt du transport de l'hôte : toutes les notes sont relâchées (plus de note qui continue quand on arrête le DAW).
// Sans allocation, utilisable dans le thread audio.
#include <array>
#include <functional>

struct NoteGuard
{
    bool pedal = false, wasPlaying = false;
    std::array<bool, 128> held {}, deferred {};

    void reset() { pedal = false; held.fill (false); deferred.fill (false); }

    // renvoie vrai si le Note Off doit être transmis maintenant
    bool noteOff (int note) { note &= 127; held[(size_t) note] = false; if (pedal) { deferred[(size_t) note] = true; return false; } return true; }
    void noteOn (int note) { note &= 127; held[(size_t) note] = true; deferred[(size_t) note] = false; }

    // pédale ; à chaque relâchement, appelle off(note) pour les notes différées qui ne sont plus tenues
    template <typename Off> void sustain (bool down, Off&& off)
    {
        if (down) { pedal = true; return; }
        pedal = false;
        for (int n = 0; n < 128; ++n) if (deferred[(size_t) n]) { deferred[(size_t) n] = false; if (! held[(size_t) n]) off (n); }
    }

    // à appeler une fois par bloc ; vrai quand le transport vient de s'arrêter
    bool transportStopped (bool isPlaying) { const bool stop = wasPlaying && ! isPlaying; wasPlaying = isPlaying; if (stop) reset(); return stop; }
};
