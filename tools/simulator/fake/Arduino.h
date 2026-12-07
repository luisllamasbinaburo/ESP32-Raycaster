// Minimal Arduino API so the sketch can be compiled and run on a PC.
// Time is simulated: millis() only advances with delay() / SimAdvance(),
// so every run gives the same images.
#pragma once

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#ifndef PI
#define PI 3.1415926535897932384626433832795
#endif

template <typename T, typename L, typename H>
inline T constrain(T x, L low, H high) { return x < low ? (T)low : (x > high ? (T)high : x); }

extern unsigned long g_simMillis;

inline unsigned long millis() { return g_simMillis; }
inline void SimAdvance(unsigned long ms) { g_simMillis += ms; }
inline void delay(unsigned long ms) { SimAdvance(ms); }
