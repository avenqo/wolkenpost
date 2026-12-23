// Wolkenpost – display layers.
//
// Layers are kept in priority order. Each frame the first active layer draws the display;
// a higher layer interrupts a lower one, and the interrupted layer keeps its state, so it
// resumes where it stopped. The halo is asked separately in the same order: the first
// active layer that wants the halo gets it, otherwise it stays dark. The night light is added in
// main.cpp: it shows only while the display is off and it is dark.
//
// Priorities as in the feature concept (implemented: Info, Warning, Telegram message, New Year's Eve, Telegram
// countdown, Welcome back and the base rotation with Telegram period messages as an extra page; birthdays,
// special days and news follow). New Year's Eve (23:59 to 00:10) comes before messages and countdowns, so only the info
// page and official warnings cut into it; a message waits until the show is over. The end of a Telegram countdown
// (last minute and greeting at zero) has the same rank, right after New Year's Eve.
//   0 Info page (hold 10 s)   1 Warning   5 New Year's Eve   5b Countdown end   2 Message (Telegram)   3 Birthday
//   4 Countdown
//   6 Welcome back            7 Special day   8 News   9 Base rotation (period messages from Telegram as a page)
#pragma once
#include "config.h"

class Layer {
public:
  virtual const char* name() const = 0;
  virtual bool active(uint32_t now) = 0;          // wants the display now
  virtual void draw(uint32_t now) = 0;            // draw into fb (already cleared)
  virtual bool drawHalo(uint32_t now) { (void)now; return false; }   // true: this layer owns the halo
  virtual bool haloAlways() const { return false; }  // asked for the halo even while it does not want the display
  virtual bool isMessage() const { return true; } // tap acknowledges a message; on the base it turns the page
  virtual void ack() {}                           // tap while this layer shows
  virtual void replay() {}                        // double tap: show again
  virtual uint8_t scene(uint32_t now) const { (void)now; return 0; }   // a change fades the display over
};

void   layersBegin();
// Seconds per page of the base rotation (PAGE_SECS_DEFAULT order), 0 = page off.
const uint8_t PAGE_COUNT = 6;
extern const char* const PAGE_NAMES[PAGE_COUNT];   // German, for the web interface
const uint8_t* pageSecs();
bool   pageSecsSet(const uint8_t* secs);            // checks, applies and saves to flash; false on a bad value or flash error
Layer* layersDraw(uint32_t now);    // draws display and halo of the current frame, returns the layer shown
void   layersTap(uint32_t now);
void   layersDoubleTap(uint32_t now);
void   layersShowInfo();
void   layersShowIp();          // IP address, scrolls twice (first Wi-Fi connection after power-on)
void   layersWelcome();             // first motion after a long absence
const char* layersCurrentName();
bool   layersAwayHalo(uint32_t now);   // nobody present: clears the frame, draws the warning halo if there is one
