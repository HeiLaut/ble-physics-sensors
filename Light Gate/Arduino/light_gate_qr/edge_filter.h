// Filtert die Flanken der Lichtschranke nach Pulsdauer.
// Ohne Arduino-Abhaengigkeit, damit am PC testbar.
#pragma once
#include <stdint.h>

// Ein gezaehlter Durchgang, Zeiten in us
struct Pass {
  int64_t darkStart;  // Beginn der Verdunklung
  int64_t darkEnd;    // Ende der Verdunklung (= Triggerzeit)
};

// Ein Pegelwechsel gilt erst, wenn der neue Pegel stableUs lang anhaelt.
// Kuerzere Pulse (Prellen, Rauschen) werden verworfen. Der Zeitstempel ist die
// Flanke selbst, die Wartezeit verfaelscht also keine Messwerte.
// Gezaehlt wird das Ende der Verdunklung, fruehestens debounceUs nach dem letzten.
class EdgeFilter {
public:
  uint32_t rejected = 0;     // verworfene Pulse
  int64_t  maxRejected = 0;  // laengster verworfener Puls (us)
  uint32_t locked = 0;       // durch debounceUs unterdrueckte Trigger

  EdgeFilter(uint32_t stableUs, uint32_t debounceUs)
    : stableUs(stableUs), debounceUs(debounceUs) {}

  void begin(bool isDark) { dark = isDark; pending = false; }

  // Naechste Flanke (zeitlich geordnet). true: Durchgang abgeschlossen, steht in p.
  bool edge(int64_t t, bool isDark, Pass &p) {
    bool done = poll(t, p);  // hat der vorige Wechsel bis zu dieser Flanke gehalten?
    if (isDark != dark) {
      if (!pending) { pending = true; since = t; }
    } else if (pending) {
      pending = false;
      rejected++;
      if (t - since > maxRejected) maxRejected = t - since;
    }
    return done;
  }

  // Ohne neue Flanke aufrufen: bestaetigt den letzten Wechsel nach stableUs.
  bool poll(int64_t now, Pass &p) {
    if (!pending || now - since < (int64_t)stableUs) return false;
    pending = false;
    dark = !dark;
    if (dark) { darkStart = since; return false; }
    if (counted && since - lastEnd < (int64_t)debounceUs) { locked++; return false; }
    counted = true;
    lastEnd = since;
    p.darkStart = darkStart;
    p.darkEnd = since;
    return true;
  }

private:
  uint32_t stableUs, debounceUs;
  bool dark = false, pending = false, counted = false;
  int64_t since = 0, darkStart = 0, lastEnd = 0;
};
