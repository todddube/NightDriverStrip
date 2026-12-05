//+--------------------------------------------------------------------------
//
// File:        board/mesmerizer.h
//
// NightDriverStrip - (c) 2018 Plummer's Software LLC.  All Rights Reserved.
//
// This file is part of the NightDriver software project.
//
//    NightDriver is free software: you can redistribute it and/or modify
//    it under the terms of the GNU General Public License as published by
//    the Free Software Foundation, either version 3 of the License, or
//    (at your option) any later version.
//
//    NightDriver is distributed in the hope that it will be useful,
//    but WITHOUT ANY WARRANTY; without even the implied warranty of
//    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//    GNU General Public License for more details.
//
//    You should have received a copy of the GNU General Public License
//    along with Nightdriver.  It is normally found in copying.txt
//    If not, see <https://www.gnu.org/licenses/>.
//
// Description:
//
//    The Mesmerizer board profile: what the hardware is and which features the firmware
//    builds in. It is force-included into every translation unit by platformio.ini
//    (-include), libraries too, so it behaves exactly like the -D flags it replaced.
//    Everything here is a macro rather than constexpr because the code tests these in #if.
//    Defaults for anything not set here are in globals.h.
//
//    Only BOARD_HAS_PSRAM stays a -D flag in platformio.ini: the Arduino core reads it.
//
// History:     Dec-05-2026         Moved here from platformio.ini build_flags
//
//---------------------------------------------------------------------------

#pragma once

// ---- Board -----------------------------------------------------------------
#define PROJECT_NAME            "Mesmerizer"
#define MESMERIZER              1
#define USE_PSRAM               1       // ESP32-WROVER: 4 MB PSRAM (BOARD_HAS_PSRAM is set in platformio.ini)

// ---- Display: 64x32 HUB75 matrix (SmartMatrix) -----------------------------
#define USE_HUB75               1
#define MATRIX_WIDTH            64
#define MATRIX_HEIGHT           32
#define COLOR_ORDER             EOrder::RGB
#define EFFECTS_FULLMATRIX      1       // the matrix effect set in effects.cpp
#define SHOW_FPS_ON_MATRIX      0
#define SHOW_VU_METER           1
#define MILLIS_PER_FRAME        0       // 0: each effect sets its own frame rate

// ---- Audio: on-board microphone on ADC1 channel 0 --------------------------
#define ENABLE_AUDIO            1
#define INPUT_PIN               36
#define NUM_BANDS               16

// ---- Inputs -----------------------------------------------------------------
#define ENABLE_REMOTE           1       // IR remote
#define IR_REMOTE_PIN           39
#define TOGGLE_BUTTON_0         0       // BOOT button

// ---- Network ----------------------------------------------------------------
#define ENABLE_WIFI             1
#define INCOMING_WIFI_ENABLED   1       // frames streamed from a PC (port 49152)
#define WAIT_FOR_WIFI           0       // run without Wi-Fi rather than reboot
#define TIME_BEFORE_LOCAL       2       // seconds without incoming frames before local effects resume
#define ENABLE_WEBSERVER        1
#define ENABLE_NTP              1
#define ENABLE_OTA              1
