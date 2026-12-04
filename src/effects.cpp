//+--------------------------------------------------------------------------
//
// File:        effects.cpp
//
// NightDriverStrip - (c) 2023 Plummer's Software LLC.  All Rights Reserved.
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
//    Initializer/loader and support functions/macros for effects
//
// History:     Jul-14-2021         Davepl      Split off from main.cpp
//              Sep-26-2023         Rbergen     Extracted EffectManager stuff
//---------------------------------------------------------------------------

#include <Adafruit_GFX.h>
#include <gfxfont.h>
#include <memory>

#include "globals.h"
#include "deviceconfig.h"
#include "effectfactories.h"
#include "effectmanager.h"
#include "effectsupport.h"
#include "gfxbase.h"
#include "jsonserializer.h"
#include "ledstripeffect.h"
#include "nd_network.h"
#include "values.h"

// Include the effect classes we'll need later

#include "effects/matrix/PatternClock.h"        // No matrix dependencies
#include "effects/strip/bouncingballeffect.h"   // bouncing ball effects
#include "effects/strip/doublepaletteeffect.h"  // double palette effect
#include "effects/strip/fireeffect.h"           // fire effects
#include "effects/strip/laserline.h"
#include "effects/strip/meteoreffect.h"         // meteor blend effect
#include "effects/strip/misceffects.h"
#include "effects/strip/paletteeffect.h"        // palette effects
#include "effects/strip/stareffect.h"           // star effects
#include "effects/strip/tempeffect.h"

#if ENABLE_AUDIO
    #include "effects/matrix/spectrumeffects.h" // Musis spectrum effects
    #include "effects/strip/musiceffect.h"      // Music based effects
#endif

#if FAN_SIZE
    #include "effects/strip/faneffects.h"       // Fan-based effects
#endif

#if EFFECTS_FULLMATRIX
#include <TJpg_Decoder.h>
#endif // EFFECTS_MATRIX

//
// Externals
//

#if USE_HUB75
    #include "hub75gfx.h"
#endif

#ifdef USE_WS281X
    #include "ws281xgfx.h"
#endif

#if USE_MATRIX

    #if ENABLE_WIFI
        #include "effects/matrix/PatternStocks.h"
        #include "effects/matrix/PatternSubscribers.h"
        #include "effects/matrix/PatternWeather.h"
    #endif

    #if USE_NOISE
        #include "effects/matrix/PatternNoiseSmearing.h"
        #include "effects/matrix/PatternSMSmoke.h"
    #endif

    #include "effects/matrix/PatternAlienText.h"
    #include "effects/matrix/PatternAnimatedGIF.h"
    #include "effects/matrix/PatternBounce.h"
    #include "effects/matrix/PatternCircuit.h"
    #include "effects/matrix/PatternCube.h"
    #include "effects/matrix/PatternLife.h"
    #include "effects/matrix/PatternMandala.h"
    #include "effects/matrix/PatternMaze.h"
    #include "effects/matrix/PatternMisc.h"
    #include "effects/matrix/PatternPongClock.h"
    #include "effects/matrix/PatternPulse.h"
    #include "effects/matrix/PatternQR.h"
    #include "effects/matrix/PatternRadar.h"
    #include "effects/matrix/PatternSerendipity.h"
    #include "effects/matrix/PatternSM2DDPR.h"
    #include "effects/matrix/PatternSMAmberRain.h"
    #include "effects/matrix/PatternSMBlurringColors.h"
    #include "effects/matrix/PatternSMFire2021.h"
    #include "effects/matrix/PatternSMFlowFields.h"
    #include "effects/matrix/PatternSMGamma.h"
    #include "effects/matrix/PatternSMHolidayLights.h"
    #include "effects/matrix/PatternSMHypnosis.h"
    #include "effects/matrix/PatternSMMetaBalls.h"
    #include "effects/matrix/PatternSMNoise.h"
    #include "effects/matrix/PatternSMPicasso3in1.h"
    #include "effects/matrix/PatternSMRadialFire.h"
    #include "effects/matrix/PatternSMRadialWave.h"
    #include "effects/matrix/PatternSMRainbowTunnel.h"
    #include "effects/matrix/PatternSMSnow.h"
    #include "effects/matrix/PatternSMSpiroPulse.h"
    #include "effects/matrix/PatternSMStarDeep.h"
    #include "effects/matrix/PatternSMStrobeDiffusion.h"
    #include "effects/matrix/PatternSMSupernova.h"
    #include "effects/matrix/PatternSMTwister.h"
    #include "effects/matrix/PatternSMWalkingMachine.h"
    #include "effects/matrix/PatternSpin.h"
    #include "effects/matrix/PatternSpiro.h"
    #include "effects/matrix/PatternSwirl.h"
    #include "effects/matrix/PatternWave.h"
#endif

// Global effect set version

#define EFFECT_SET_VERSION 6

// Inform the linker which effects have setting specs, and in which class member

//#if USE_HUB75 && ENABLE_WIFI
#if USE_MATRIX && ENABLE_WIFI
    INIT_EFFECT_SETTING_SPECS(PatternSubscribers, mySettingSpecs);
    INIT_EFFECT_SETTING_SPECS(PatternStocks, mySettingSpecs);
#endif

// Apple5x7 font definition - needed for WiFi-enabled matrix patterns using Adafruit-style fonts
// Define this unconditionally (guarded by ENABLE_WIFI) so the symbol is always available regardless of M5/LGFX usage.
#if USE_MATRIX
#include <FontGfx_apple5x7.h>           // Requires the SmartMatrix dependency to pick up this font
#endif

// Default and JSON factory functions + decoration for effects
DRAM_ATTR std::unique_ptr<EffectFactories> g_ptrEffectFactories = nullptr;

// This function sets up the effect factories for the effects for whatever project is being built. The ADD_EFFECT macro variations
//   are provided and used for convenience.
void LoadEffectFactories()
{
    // Check if the factories have already been loaded
    if (g_ptrEffectFactories)
        return;

    g_ptrEffectFactories = make_unique_psram<EffectFactories>();

    // Include custom effects header if available - it overrides whatever the effect set flags
    // would otherwise include.

    #if __has_include ("custom_effects.h")
      #include "custom_effects.h"
    #endif

    // Fill effect factories using new effect set flags

    // === EFFECT SETS ===
    // These sections are shared by multiple projects









    #if defined(EFFECTS_FULLMATRIX)
        TJpgDec.setJpgScale(1);
        TJpgDec.setCallback([](int16_t x, int16_t y, uint16_t w, uint16_t h, uint16_t *bitmap)
        {
            auto pgfx = g_ptrSystem->GetEffectManager().g();
            pgfx->drawRGBBitmap(x, y, bitmap, w, h);
            return true;
        });

        // Full matrix effect set for advanced displays (Mesmerizer, etc.)
        //
        // Adding, removing or reordering entries here is safe for saved config: on boot the saved
        // effects.cfg is merged with this list by factory ID (effect type + constructor arguments),
        // see EffectManager::LoadJSONEffects. New entries are appended to the device's list.
        // Changing an entry's constructor arguments makes it a new entry (its saved settings reset).
        RegisterAll(*g_ptrEffectFactories,
            Effect<SpectrumBarEffect>("Audiograph", 16, 4, 0),
            Effect<SpectrumAnalyzerEffect>("Spectrum", NUM_BANDS, spectrumAltColors, false, 0, 0, 1.6, 1.6),
            Effect<SpectrumAnalyzerEffect>("AudioWave", MATRIX_WIDTH, CRGB(0,0,40), 0, 1.25, 1.25, true),
            Effect<PatternSMRadialWave>(),
            Effect<PatternAnimatedGIF>("Fire Log", GIFIdentifier::Firelog),
            Effect<PatternAnimatedGIF>("Pacman", GIFIdentifier::Pacman),
            Effect<PatternPongClock>(),
            Effect<PatternAnimatedGIF>("Colorball", GIFIdentifier::ColorSphere),
            Effect<PatternSMFire2021>(),
            Effect<GhostWave>("GhostWave", 0, 30, false, 10),
            Effect<PatternSMGamma>(),
            Effect<PatternAnimatedGIF>("Rings", GIFIdentifier::ThreeRings),
            Effect<PatternAnimatedGIF>("Atomic", GIFIdentifier::Atomic),
            Effect<PatternAnimatedGIF>("Bananaman", GIFIdentifier::Banana, true, CRGB::DarkBlue),
            Effect<PatternSMMetaBalls>(),
            Effect<PatternSMSupernova>(),
            Effect<PatternCube>(),
            Effect<PatternAnimatedGIF>("Tesseract", GIFIdentifier::Tesseract),
            Effect<PatternAnimatedGIF>("Nyancat", GIFIdentifier::Nyancat),
            Effect<PatternLife>(),
            Effect<PatternCircuit>(),
            Effect<SpectrumAnalyzerEffect>("USA", NUM_BANDS, USAColors_p, true, 0, 0, 0.75, 0.75),
            Effect<SpectrumAnalyzerEffect>("Spectrum 2", 32, spectrumBasicColors, false, 100, 0, 0.75, 0.75),
            Effect<SpectrumAnalyzerEffect>("Spectrum++", NUM_BANDS, spectrumBasicColors, false, 0, 40, -1.0, 2.0),
            Effect<WaveformEffect>("WaveIn", 8),
            Effect<GhostWave>("WaveOut", 0, 0, true, 0),
            Effect<StarEffect<MusicStar>>("Stars", RainbowColors_p, 1.0, 1, LINEARBLEND, 2.0, 0.5, 10.0)
        );

        #if ENABLE_WIFI
        RegisterAll(*g_ptrEffectFactories,
            Effect<PatternStocks>(),
            Effect<PatternSubscribers>(),
            Effect<PatternWeather>()
        );
        #endif

        RegisterAll(*g_ptrEffectFactories,
            Effect<PatternSMSmoke>(),
            Effect<GhostWave>("PlasmaWave", 0, 255, false),
            Effect<PatternSMNoise>("Shikon", PatternSMNoise::EffectType::Shikon_t),
            Effect<PatternSMRadialFire>(),
            Effect<PatternSMFlowFields>(),
            Effect<PatternSMBlurringColors>(),
            Effect<PatternSMWalkingMachine>(),
            Effect<PatternSMHypnosis>(),
            Effect<PatternSMStarDeep>(),
            Effect<PatternSM2DDPR>(),
            Effect<PatternSMPicasso3in1>("Lines", 38),
            Effect<PatternSMPicasso3in1>("Circles", 73),
            Effect<PatternSMAmberRain>(),
            Effect<PatternSMStrobeDiffusion>(),
            Effect<PatternSMRainbowTunnel>(),
            Effect<PatternSMSpiroPulse>(),
            Effect<PatternSMTwister>(),
            Effect<PatternSMHolidayLights>(),
            Effect<PatternRose>(),
            Effect<PatternPinwheel>(),
            Effect<PatternSunburst>(),
            Effect<PatternClock>(),
            Effect<PatternAlienText>(),
            Effect<PatternPulsar>(),
            Effect<PatternBounce>(),
            Effect<PatternWave>(),
            Effect<PatternSwirl>(),
            Effect<PatternSerendipity>(),
            Effect<PatternMandala>(),
            Effect<PatternMunch>(),
            Effect<PatternMaze>(),
            Effect<PatternSMSnow>()
        );
    #endif














    // Default fallback if no set contributed any effect
    if (g_ptrEffectFactories->IsEmpty())
    {
        RegisterAll(*g_ptrEffectFactories,
            Effect<RainbowFillEffect>(6, 2)
        );
    }

    // If this assert fires, you have not defined any effects in the table above.  If adding a new config, you need to
    // add the list of effects in this table as shown for the various other existing configs.  You MUST have at least
    // one effect even if it's the Status effect.

    assert(!g_ptrEffectFactories->IsEmpty());

    auto factoriesHashString = fnv1a::hash_to_string(fnv1a::hash<uint64_t>(g_ptrEffectFactories->FactoryIDs()));
    g_ptrEffectFactories->HashString(factoriesHashString);
}
