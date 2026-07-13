#pragma once
#include <Arduino.h>

// Onboard "black box" for debugging a rare hang without a USB cable.
//
// On every boot it records WHY the previous boot ended (esp_reset_reason),
// counts reboots, and remembers roughly how long the last session survived.
// All of it is exposed over WiFi at  http://<device-ip>/status  so you can
// read it from a phone whenever you like -- no serial needed.
//
// Reset-reason cheat sheet (what /status will show):
//   POWERON        normal power-up
//   SW             software restart (e.g. the WiFi-connect retry)
//   BROWNOUT       power sag  <-- the prime suspect
//   PANIC          a code crash
//   TASK_WDT/INT_WDT  a true hang the watchdog caught and recovered

// Read persisted counters, capture this boot's reset reason, start the web
// server. Call once in setup(), after WiFi is up.
void diagBegin();

// Service the status web server and update the "still alive" heartbeat.
// Call every loop() iteration.
void diagHandle();
