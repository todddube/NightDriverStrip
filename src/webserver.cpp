//+--------------------------------------------------------------------------
//
// File:        webserver.cpp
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
//   Implementations for some of the web server methods declared in webserver.h
//
// History:     Apr-18-2023         Rbergen     Created
//              Apr-28-2023         Rbergen     Reduce code duplication
//---------------------------------------------------------------------------

#include "globals.h"
#include "build_timestamp.h"

#if ENABLE_WEBSERVER

#include "webserver.h"

#include <AsyncJson.h>
#include <FS.h>
#include <cerrno>
#include <climits>
#include <utility>

#include "deviceconfig.h"
#include "effectmanager.h"
#include "improvserial.h"
#include "ledstripeffect.h"
#include "soundanalyzer.h"
#include "systemcontainer.h"
#include "taskmgr.h"
#include "values.h"

// Static member initializers

// Maps settings for which a validator is available to the invocation thereof
const std::map<String, CWebServer::ValueValidator> CWebServer::settingValidators
{
    { DeviceConfig::OpenWeatherApiKeyTag, [](const String& value) { return g_ptrSystem->GetDeviceConfig().ValidateOpenWeatherAPIKey(value); } },
    { DeviceConfig::PowerLimitTag,        [](const String& value) { return g_ptrSystem->GetDeviceConfig().ValidatePowerLimit(value); } },
    { DeviceConfig::BrightnessTag,        [](const String& value) { return g_ptrSystem->GetDeviceConfig().ValidateBrightness(value); } }
};

std::vector<SettingSpec, psram_allocator<SettingSpec>> CWebServer::mySettingSpecs = {};
std::vector<std::reference_wrapper<SettingSpec>> CWebServer::deviceSettingSpecs{};

// Member function template specializations

// Push param that represents a bool. Values considered true are text "true" and any whole number not equal to 0
template<>
bool CWebServer::PushPostParamIfPresent<bool>(const AsyncWebServerRequest * pRequest, const String &paramName, ValueSetter<bool> setter)
{
    return PushPostParamIfPresent<bool>(pRequest, paramName, std::move(setter), [](const AsyncWebParameter * param) constexpr
    {
        return BoolFromText(param->value());
    });
}

// Push param that represents a size_t
template<>
bool CWebServer::PushPostParamIfPresent<size_t>(const AsyncWebServerRequest * pRequest, const String &paramName, ValueSetter<size_t> setter)
{
    return PushPostParamIfPresent<size_t>(pRequest, paramName, std::move(setter), [](const AsyncWebParameter * param) constexpr
    {
        return strtoul(param->value().c_str(), nullptr, 10);
    });
}

// Push param that represents an int. A value that isn't a whole number in int range is ignored:
// std::stoi used to throw here, which is uncaught on the async_tcp task and rebooted the device.
template<>
bool CWebServer::PushPostParamIfPresent<int>(const AsyncWebServerRequest * pRequest, const String &paramName, ValueSetter<int> setter)
{
    if (!pRequest->hasParam(paramName, true, false))
        return false;

    const char * text = pRequest->getParam(paramName, true, false)->value().c_str();
    char * end = nullptr;
    errno = 0;
    long value = strtol(text, &end, 10);

    if (end == text || *end != '\0' || errno == ERANGE || value < INT_MIN || value > INT_MAX)
    {
        debugW("Ignoring invalid integer for %s: \"%s\"", paramName.c_str(), text);
        return false;
    }

    return setter(static_cast<int>(value));
}

// Push param that represents a color
template<>
bool CWebServer::PushPostParamIfPresent<CRGB>(const AsyncWebServerRequest * pRequest, const String &paramName, ValueSetter<CRGB> setter)
{
    return PushPostParamIfPresent<CRGB>(pRequest, paramName, std::move(setter), [](const AsyncWebParameter * param) constexpr
    {
        return CRGB(strtoul(param->value().c_str(), nullptr, 10));
    });
}

// Add CORS header to and send JSON response
template<>
void CWebServer::AddCORSHeaderAndSendResponse<AsyncJsonResponse>(AsyncWebServerRequest * pRequest, AsyncJsonResponse * pResponse)
{
    pResponse->setLength();
    AddCORSHeaderAndSendResponse<AsyncWebServerResponse>(pRequest, pResponse);
}

// Minimal control page served instead of the full UI when "Lite web UI" is enabled. It fetches the
// effect list once, and again after each action; it opens no WebSockets and does no polling.
static const char LiteUiPage[] PROGMEM = R"LITE(<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>NightDriverStrip</title>
<style>body{margin:0;min-height:100vh;display:flex;flex-direction:column;align-items:center;justify-content:center;gap:18px;
font:16px system-ui,sans-serif;background:#f6f8fa;color:#1f2328;text-align:center}
@media(prefers-color-scheme:dark){body{background:#0d1117;color:#e6edf3}}
h1{font-size:clamp(28px,8vw,44px);margin:0}small{opacity:.7}
button{font:inherit;padding:10px 18px;border-radius:6px;border:1px solid #8b949e;background:transparent;color:inherit;cursor:pointer}
button.p{background:#0969da;border-color:#0969da;color:#fff}a{color:#0969da}</style>
<small>NIGHTDRIVERSTRIP &middot; LITE</small><h1 id="n">&hellip;</h1><small id="m"></small>
<div><button id="b">&#9664; Previous</button> <button id="f" class="p">Next &#9654;</button></div>
<small id="e" style="color:#d1242f"></small><a href="/?ui=full">Open full UI</a>
<script>
const $=i=>document.getElementById(i);
async function load(){try{const d=await(await fetch('/effects')).json();
$('n').textContent=d.Effects[d.currentEffect].name;
$('m').textContent=d.eternalInterval?'Held on this effect':'Changes every '+Math.round(d.effectInterval/1000)+'s';
$('e').textContent=''}catch(x){$('e').textContent='Cannot reach the device'}}
async function go(p){try{const r=await fetch(p,{method:'POST'});if(!r.ok)throw 0}catch(x){$('e').textContent='Request failed'}setTimeout(load,300)}
$('b').onclick=()=>go('/previousEffect');$('f').onclick=()=>go('/nextEffect');load();
</script></html>)LITE";

bool CWebServer::IsLiteUi()
{
    return g_ptrSystem->GetDeviceConfig().LiteUi();
}

void CWebServer::ServeUiRoot(const char strUri[], EmbeddedWebFile &file)
{
    _server.on(strUri, HTTP_GET, [strUri, file](AsyncWebServerRequest *request)
    {
        Serial.printf("GET for: %s\n", strUri);

        const AsyncWebParameter * pUi = request->hasParam("ui") ? request->getParam("ui") : nullptr;
        bool wantFull = pUi && pUi->value() == "full";

        if (IsLiteUi() && !wantFull)
        {
            AddCORSHeaderAndSendResponse(request, request->beginResponse(200, "text/html", LiteUiPage));
            return;
        }

        AsyncWebServerResponse *response = request->beginResponse(200, file.type, file.contents, file.length);
        if (file.encoding)
            response->addHeader("Content-Encoding", file.encoding);

        AddCORSHeaderAndSendResponse(request, response);
    });
}

// Member function implementations

// begin - register page load handlers and start serving pages
void CWebServer::begin()
{
    [[maybe_unused]] extern const uint8_t html_start[] asm("_binary_site_dist_index_html_gz_start");
    [[maybe_unused]] extern const uint8_t html_end[] asm("_binary_site_dist_index_html_gz_end");
    [[maybe_unused]] extern const uint8_t js_start[] asm("_binary_site_dist_index_js_gz_start");
    [[maybe_unused]] extern const uint8_t js_end[] asm("_binary_site_dist_index_js_gz_end");
    [[maybe_unused]] extern const uint8_t ico_start[] asm("_binary_site_dist_favicon_ico_gz_start");
    [[maybe_unused]] extern const uint8_t ico_end[] asm("_binary_site_dist_favicon_ico_gz_end");
    [[maybe_unused]] extern const uint8_t timezones_start[] asm("_binary_config_timezones_json_start");
    [[maybe_unused]] extern const uint8_t timezones_end[] asm("_binary_config_timezones_json_end");

    EmbeddedWebFile html_file(html_start, html_end, "text/html", "gzip");
    EmbeddedWebFile js_file(js_start, js_end, "application/javascript", "gzip");
    EmbeddedWebFile ico_file(ico_start, ico_end, "image/vnd.microsoft.icon", "gzip");
    EmbeddedWebFile timezones_file(timezones_start, timezones_end - 1, "text/json"); // end - 1 because of zero-termination

    debugI("Embedded html file size: %zu", (size_t)html_file.length);
    debugI("Embedded jsx file size: %zu", (size_t)js_file.length);
    debugI("Embedded ico file size: %zu", (size_t)ico_file.length);
    debugI("Embedded timezones file size: %zu", (size_t)timezones_file.length);

    _staticStats.HeapSize = ESP.getHeapSize();
    _staticStats.DmaHeapSize = heap_caps_get_total_size(MALLOC_CAP_DMA);
    _staticStats.PsramSize = ESP.getPsramSize();
    _staticStats.ChipModel = ESP.getChipModel();
    _staticStats.ChipCores = ESP.getChipCores();
    _staticStats.CpuFreqMHz = ESP.getCpuFreqMHz();
    _staticStats.SketchSize = ESP.getSketchSize();
    _staticStats.FreeSketchSpace = ESP.getFreeSketchSpace();
    _staticStats.FlashChipSize = ESP.getFlashChipSize();

    debugI("Connecting Web Endpoints");

    // SPIFFS file requests

    _server.on("/effectsConfig",         HTTP_GET,  [](AsyncWebServerRequest* pRequest) { pRequest->send(SPIFFS, EFFECTS_CONFIG_FILE,   "text/json"); });
    #if ENABLE_IMPROV_LOGGING
        _server.on(IMPROV_LOG_FILE,      HTTP_GET,  [](AsyncWebServerRequest* pRequest) { pRequest->send(SPIFFS, IMPROV_LOG_FILE,       "text/plain"); });
    #endif

    // Instance handler requests

    _server.on("/statistics/static",     HTTP_GET,  [this](AsyncWebServerRequest* pRequest)
                                                    { this->GetStatistics(pRequest, StatisticsType::Static); });
    _server.on("/statistics/dynamic",    HTTP_GET,  [this](AsyncWebServerRequest* pRequest)
                                                    { this->GetStatistics(pRequest, StatisticsType::Dynamic); });
    _server.on("/statistics",            HTTP_GET,  [this](AsyncWebServerRequest* pRequest)
                                                    { this->GetStatistics(pRequest); });
    _server.on("/getStatistics",         HTTP_GET,  [this](AsyncWebServerRequest* pRequest)
                                                    { this->GetStatistics(pRequest); });

    // Static handler requests

    _server.on("/effects",               HTTP_GET,  GetEffectListText);
    _server.on("/getEffectList",         HTTP_GET,  GetEffectListText);
    _server.on("/nextEffect",            HTTP_POST, NextEffect);
    _server.on("/previousEffect",        HTTP_POST, PreviousEffect);

    _server.on("/currentEffect",         HTTP_POST, SetCurrentEffectIndex);
    _server.on("/setCurrentEffectIndex", HTTP_POST, SetCurrentEffectIndex);
    _server.on("/enableEffect",          HTTP_POST, EnableEffect);
    _server.on("/disableEffect",         HTTP_POST, DisableEffect);
    _server.on("/moveEffect",            HTTP_POST, MoveEffect);
    _server.on("/copyEffect",            HTTP_POST, CopyEffect);
    _server.on("/deleteEffect",          HTTP_POST, DeleteEffect);

    _server.on("/settings/effect/specs", HTTP_GET,  GetEffectSettingSpecs);
    _server.on("/settings/effect",       HTTP_GET,  GetEffectSettings);
    _server.on("/settings/effect",       HTTP_POST, SetEffectSettings);
    _server.on("/settings/validated",    HTTP_POST, ValidateAndSetSetting);
    _server.on("/settings/specs",        HTTP_GET,  GetSettingSpecs);
    _server.on("/settings",              HTTP_GET,  GetSettings);
    _server.on("/settings",              HTTP_POST, SetSettings);

    _server.on("/reset",                 HTTP_POST, Reset);

    // Embedded file requests

    ServeEmbeddedFile("/timezones.json", timezones_file);

    #if ENABLE_WEB_UI
        debugI("Web UI URL pathnames enabled");

        ServeUiRoot("/", html_file);
        ServeUiRoot("/index.html", html_file);
        ServeEmbeddedFile("/index.js", js_file);
        ServeEmbeddedFile("/favicon.ico", ico_file);
    #endif

    // Not found handler

    _server.onNotFound([](AsyncWebServerRequest *request)
    {
        if (request->method() == HTTP_OPTIONS) {
            request->send(CWebServer::HttpOk);                                // Apparently needed for CORS: https://github.com/me-no-dev/ESPAsyncWebServer
        } else {
                debugW("Failed GET for %s\n", request->url().c_str() );
            request->send(CWebServer::HttpNotFound);
        }
    });

    _server.begin();

    debugI("HTTP server started");
}

bool CWebServer::IsPostParamTrue(AsyncWebServerRequest * pRequest, const String & paramName)
{
    bool returnValue = false;

    PushPostParamIfPresent<bool>(pRequest, paramName, [&returnValue](auto value) { returnValue = value; return true; });

    return returnValue;
}

std::optional<size_t> CWebServer::RequireEffectIndex(AsyncWebServerRequest * pRequest, const char * paramName, bool post,
                                                     const char * idParamName)
{
    // An instance id wins over an index: another client's reorder can change an index between
    // the caller's GET /effects and this request, but never an id.
    if (idParamName && pRequest->hasParam(idParamName, post, false))
    {
        const String& text = pRequest->getParam(idParamName, post, false)->value();
        char * end = nullptr;
        unsigned long id = strtoul(text.c_str(), &end, 10);

        if (text.isEmpty() || !isdigit(static_cast<unsigned char>(text[0])) || *end != '\0')
        {
            AddCORSHeaderAndSendBadRequest(pRequest, String(idParamName) + " must be a whole number");
            return std::nullopt;
        }

        const auto& effects = g_ptrSystem->GetEffectManager().EffectsList();
        for (size_t i = 0; i < effects.size(); i++)
            if (effects[i]->InstanceId() == id)
                return i;

        AddCORSHeaderAndSendError(pRequest, HttpNotFound,
                                  String("No effect with ") + idParamName + " " + text + " (deleted, or the device restarted)");
        return std::nullopt;
    }

    if (!pRequest->hasParam(paramName, post, false))
    {
        AddCORSHeaderAndSendBadRequest(pRequest, String("Missing parameter ") + paramName
                                       + (idParamName ? String(" or ") + idParamName : String()));
        return std::nullopt;
    }

    const String& text = pRequest->getParam(paramName, post, false)->value();
    char * end = nullptr;
    unsigned long index = strtoul(text.c_str(), &end, 10);

    if (text.isEmpty() || !isdigit(static_cast<unsigned char>(text[0])) || *end != '\0')
    {
        AddCORSHeaderAndSendBadRequest(pRequest, String(paramName) + " must be a whole number");
        return std::nullopt;
    }

    if (index >= g_ptrSystem->GetEffectManager().EffectCount())
    {
        AddCORSHeaderAndSendError(pRequest, HttpNotFound, String("No effect at ") + paramName + " " + text);
        return std::nullopt;
    }

    return index;
}

void CWebServer::SendBufferOverflowResponse(AsyncWebServerRequest * pRequest)
{
    AddCORSHeaderAndSendResponse(
        pRequest,
        pRequest->beginResponse(
            CWebServer::HttpInternalServerError,
            "text/json",
            "{\"message\": \"JSON response buffer overflow\"}"
        )
    );
}

void CWebServer::GetEffectListText(AsyncWebServerRequest * pRequest)
{
    debugV("GetEffectListText");

    auto response = new AsyncJsonResponse();
    auto& j = response->getRoot();
    auto& effectManager = g_ptrSystem->GetEffectManager();
    auto effectsLock = effectManager.LockEffects();

    j["currentEffect"]         = effectManager.GetCurrentEffectIndex();
    j["millisecondsRemaining"] = effectManager.GetTimeRemainingForCurrentEffect();
    j["eternalInterval"]       = effectManager.IsIntervalEternal();
    j["effectInterval"]        = effectManager.GetInterval();

    for (const auto& effect : effectManager.EffectsList())
    {
        auto effectDoc = CreateJsonDocument();

        effectDoc["name"]    = effect->FriendlyName();
        effectDoc["enabled"] = effect->IsEnabled();
        effectDoc["core"]    = effect->IsCoreEffect();
        effectDoc["id"]      = effect->InstanceId();       // stable across reorders, for this boot
        if (effect->FactoryID())
            effectDoc["fi"]  = fnv1a::hash_to_string(effect->FactoryID());   // stable across boots (core effects)

        if (!j["Effects"].add(effectDoc))
        {
            debugV("JSON response buffer overflow!");
            SendBufferOverflowResponse(pRequest);
            return;
        }
    }

    AddCORSHeaderAndSendResponse(pRequest, response);
}

void CWebServer::GetStatistics(AsyncWebServerRequest * pRequest, StatisticsType statsType) const
{
    debugV("GetStatistics");

    auto response = new AsyncJsonResponse();
    auto& j = response->getRoot();

    if ((statsType & StatisticsType::Static) != StatisticsType::None)
    {
        j["MATRIX_WIDTH"]          = MATRIX_WIDTH;
        j["MATRIX_HEIGHT"]         = MATRIX_HEIGHT;
        j["FRAMES_SOCKET"]         = !!COLORDATA_WEB_SOCKET_ENABLED && !IsLiteUi();
        j["EFFECTS_SOCKET"]        = !!EFFECTS_WEB_SOCKET_ENABLED;
        j["CHIP_MODEL"]            = _staticStats.ChipModel;
        j["CHIP_CORES"]            = _staticStats.ChipCores;
        j["CHIP_SPEED"]            = _staticStats.CpuFreqMHz;
        j["PROG_SIZE"]             = _staticStats.SketchSize;
        j["CODE_SIZE"]             = _staticStats.SketchSize;
        j["FLASH_SIZE"]            = _staticStats.FlashChipSize;
        j["HEAP_SIZE"]             = _staticStats.HeapSize;
        j["DMA_SIZE"]              = _staticStats.DmaHeapSize;
        j["PSRAM_SIZE"]            = _staticStats.PsramSize;
        j["CODE_FREE"]             = _staticStats.FreeSketchSpace;
        j["FS_SIZE"]               = SPIFFS.totalBytes();
        j["FS_USED"]               = SPIFFS.usedBytes();
        j["BUILD_INFO"]            = BUILD_TIMESTAMP;
        j["FLASH_VERSION"]         = FLASH_VERSION;
        j["FLASH_VERSION_NAME"]    = FLASH_VERSION_NAME;
    }

    if ((statsType & StatisticsType::Dynamic) != StatisticsType::None)
    {
        j["LED_FPS"]               = g_Values.FPS;
        j["SERIAL_FPS"]            = g_Analyzer.SerialFPS();
        j["AUDIO_FPS"]             = g_Analyzer.AudioFPS();
        j["HEAP_FREE"]             = ESP.getFreeHeap();
        j["HEAP_MIN"]              = ESP.getMinFreeHeap();
        j["DMA_FREE"]              = heap_caps_get_free_size(MALLOC_CAP_DMA);
        j["DMA_MIN"]               = heap_caps_get_largest_free_block(MALLOC_CAP_DMA);
        j["PSRAM_FREE"]            = ESP.getFreePsram();
        j["PSRAM_MIN"]             = ESP.getMinFreePsram();
        auto& taskManager = g_ptrSystem->GetTaskManager();

        j["CPU_USED"]              = taskManager.GetCPUUsagePercent();
        j["CPU_USED_CORE0"]        = taskManager.GetCPUUsagePercent(0);
        j["CPU_USED_CORE1"]        = taskManager.GetCPUUsagePercent(1);
    }

    AddCORSHeaderAndSendResponse(pRequest, response);
}

// The effect endpoints below answer 400 for a missing or malformed index, 404 for an index with no
// effect, and 200 only when the change was applied. They used to answer 200 in every case.

void CWebServer::SetCurrentEffectIndex(AsyncWebServerRequest * pRequest)
{
    debugV("SetCurrentEffectIndex");
    auto& effectManager = g_ptrSystem->GetEffectManager();
    auto effectsLock = effectManager.LockEffects();

    auto index = RequireEffectIndex(pRequest, "currentEffectIndex");
    if (!index)
        return;

    effectManager.SetCurrentEffectIndex(*index);
    AddCORSHeaderAndSendOKResponse(pRequest);
}

void CWebServer::EnableEffect(AsyncWebServerRequest * pRequest)
{
    debugV("EnableEffect");
    auto& effectManager = g_ptrSystem->GetEffectManager();
    auto effectsLock = effectManager.LockEffects();

    auto index = RequireEffectIndex(pRequest, "effectIndex");
    if (!index)
        return;

    effectManager.EnableEffect(*index);
    AddCORSHeaderAndSendOKResponse(pRequest);
}

void CWebServer::DisableEffect(AsyncWebServerRequest * pRequest)
{
    debugV("DisableEffect");
    auto& effectManager = g_ptrSystem->GetEffectManager();
    auto effectsLock = effectManager.LockEffects();

    auto index = RequireEffectIndex(pRequest, "effectIndex");
    if (!index)
        return;

    effectManager.DisableEffect(*index);
    AddCORSHeaderAndSendOKResponse(pRequest);
}

void CWebServer::MoveEffect(AsyncWebServerRequest * pRequest)
{
    debugV("MoveEffect");
    auto& effectManager = g_ptrSystem->GetEffectManager();
    auto effectsLock = effectManager.LockEffects();

    auto fromIndex = RequireEffectIndex(pRequest, "effectIndex");
    if (!fromIndex)
        return;

    auto toIndex = RequireEffectIndex(pRequest, "newIndex", true, nullptr);   // a position, not an effect
    if (!toIndex)
        return;

    effectManager.MoveEffect(*fromIndex, *toIndex);
    AddCORSHeaderAndSendOKResponse(pRequest);
}

void CWebServer::CopyEffect(AsyncWebServerRequest * pRequest)
{
    debugV("CopyEffect");
    auto& effectManager = g_ptrSystem->GetEffectManager();
    auto effectsLock = effectManager.LockEffects();

    auto index = RequireEffectIndex(pRequest, "effectIndex");
    if (!index)
        return;

    auto effect = effectManager.CopyEffect(*index);
    if (!effect)
    {
        AddCORSHeaderAndSendBadRequest(pRequest, "This effect can't be copied");
        return;
    }

    ApplyEffectSettings(pRequest, effect);

    if (effectManager.AppendEffect(effect))
        SendEffectSettingsResponse(pRequest, effect);
    else
        AddCORSHeaderAndSendError(pRequest, HttpInternalServerError, "Could not initialize the copied effect");
}

void CWebServer::DeleteEffect(AsyncWebServerRequest * pRequest)
{
    debugV("DeleteEffect");
    auto& effectManager = g_ptrSystem->GetEffectManager();
    auto effectsLock = effectManager.LockEffects();

    auto index = RequireEffectIndex(pRequest, "effectIndex");
    if (!index)
        return;

    if (effectManager.EffectsList()[*index]->IsCoreEffect())
    {
        AddCORSHeaderAndSendBadRequest(pRequest, "Can't delete core effect");
        return;
    }

    effectManager.DeleteEffect(*index);
    AddCORSHeaderAndSendOKResponse(pRequest);
}

void CWebServer::NextEffect(AsyncWebServerRequest * pRequest)
{
    debugV("NextEffect");
    g_ptrSystem->GetEffectManager().NextEffect();
    AddCORSHeaderAndSendOKResponse(pRequest);
}

void CWebServer::PreviousEffect(AsyncWebServerRequest * pRequest)
{
    debugV("PreviousEffect");
    g_ptrSystem->GetEffectManager().PreviousEffect();
    AddCORSHeaderAndSendOKResponse(pRequest);
}

void CWebServer::SendSettingSpecsResponse(AsyncWebServerRequest * pRequest, const std::vector<std::reference_wrapper<SettingSpec>> & settingSpecs)
{
    auto response = new AsyncJsonResponse();
    auto jsonArray = response->getRoot().to<JsonArray>();

    for (const auto& specWrapper : settingSpecs)
    {
        const auto& spec = specWrapper.get();
        auto specObject = jsonArray.add<JsonObject>();

        auto jsonDoc = CreateJsonDocument();

        jsonDoc["name"] = spec.Name;
        jsonDoc["friendlyName"] = spec.FriendlyName;
        if (spec.Description)
            jsonDoc["description"] = spec.Description;
        jsonDoc["type"] = to_value(spec.Type);
        jsonDoc["typeName"] = spec.TypeName();
        if (spec.HasValidation)
            jsonDoc["hasValidation"] = true;
        if (spec.MinimumValue.has_value())
            jsonDoc["minimumValue"] = spec.MinimumValue.value();
        if (spec.MaximumValue.has_value())
            jsonDoc["maximumValue"] = spec.MaximumValue.value();
        if (spec.EmptyAllowed.has_value())
            jsonDoc["emptyAllowed"] = spec.EmptyAllowed.value();
        if (spec.RequiresReboot)
            jsonDoc["requiresReboot"] = true;
        switch (spec.Access)
        {
            case SettingSpec::SettingAccess::ReadOnly:
                jsonDoc["readOnly"] = true;
                break;

            case SettingSpec::SettingAccess::WriteOnly:
                jsonDoc["writeOnly"] = true;
                break;

            default:
                // Default is read/write, so we don't need to specify that
                break;
        }

        if (jsonDoc.overflowed() || !specObject.set(jsonDoc.as<JsonObjectConst>()))
        {
            debugV("JSON response buffer overflow!");
            SendBufferOverflowResponse(pRequest);
            return;
        }
    }

    AddCORSHeaderAndSendResponse(pRequest, response);
}

const std::vector<std::reference_wrapper<SettingSpec>> & CWebServer::LoadDeviceSettingSpecs()
{
    if (deviceSettingSpecs.empty())
    {
        mySettingSpecs.emplace_back(
            "effectInterval",
            "Effect interval",
            "The duration in milliseconds that an individual effect runs, before the next effect is activated.",
            SettingSpec::SettingType::PositiveBigInteger
        );
        deviceSettingSpecs.insert(deviceSettingSpecs.end(), mySettingSpecs.begin(), mySettingSpecs.end());

        auto deviceConfigSpecs = g_ptrSystem->GetDeviceConfig().GetSettingSpecs();
        deviceSettingSpecs.insert(deviceSettingSpecs.end(), deviceConfigSpecs.begin(), deviceConfigSpecs.end());
    }

    return deviceSettingSpecs;
}

void CWebServer::GetSettingSpecs(AsyncWebServerRequest * pRequest)
{
    SendSettingSpecsResponse(pRequest, LoadDeviceSettingSpecs());
}

// Responds with current config, excluding any sensitive values
void CWebServer::GetSettings(AsyncWebServerRequest * pRequest)
{
    debugV("GetSettings");

    auto response = new AsyncJsonResponse();
    response->addHeader("Server", "NightDriverStrip");
    auto root = response->getRoot();
    JsonObject jsonObject = root.to<JsonObject>();

    // We get the serialized JSON for the device config, without any sensitive values
    g_ptrSystem->GetDeviceConfig().SerializeToJSON(jsonObject, false);
    jsonObject["effectInterval"] = g_ptrSystem->GetEffectManager().GetInterval();

    AddCORSHeaderAndSendResponse(pRequest, response);
}

// Support function that silently sets whatever settings are included in the request passed.
//   Composing a response is left to the invoker!
void CWebServer::SetSettingsIfPresent(AsyncWebServerRequest * pRequest)
{
    auto& deviceConfig = g_ptrSystem->GetDeviceConfig();
    auto& effectManager = g_ptrSystem->GetEffectManager();

    PushPostParamIfPresent<size_t>(pRequest,"effectInterval", SET_VALUE(effectManager.SetInterval(value)));
    PushPostParamIfPresent<String>(pRequest, DeviceConfig::HostnameTag, SET_VALUE(deviceConfig.SetHostname(value)));
    PushPostParamIfPresent<String>(pRequest, DeviceConfig::LocationTag, SET_VALUE(deviceConfig.SetLocation(value)));
    PushPostParamIfPresent<bool>(pRequest, DeviceConfig::LocationIsZipTag, SET_VALUE(deviceConfig.SetLocationIsZip(value)));
    PushPostParamIfPresent<String>(pRequest, DeviceConfig::CountryCodeTag, SET_VALUE(deviceConfig.SetCountryCode(value)));
    PushPostParamIfPresent<String>(pRequest, DeviceConfig::OpenWeatherApiKeyTag, SET_VALUE(deviceConfig.SetOpenWeatherAPIKey(value)));
    PushPostParamIfPresent<String>(pRequest, DeviceConfig::TimeZoneTag, SET_VALUE(deviceConfig.SetTimeZone(value)));
    PushPostParamIfPresent<bool>(pRequest, DeviceConfig::Use24HourClockTag, SET_VALUE(deviceConfig.Set24HourClock(value)));
    PushPostParamIfPresent<bool>(pRequest, DeviceConfig::UseCelsiusTag, SET_VALUE(deviceConfig.SetUseCelsius(value)));
    PushPostParamIfPresent<String>(pRequest, DeviceConfig::NTPServerTag, SET_VALUE(deviceConfig.SetNTPServer(value)));
    PushPostParamIfPresent<bool>(pRequest, DeviceConfig::RememberCurrentEffectTag, SET_VALUE(deviceConfig.SetRememberCurrentEffect(value)));
    PushPostParamIfPresent<bool>(pRequest, DeviceConfig::LiteUiTag, SET_VALUE(deviceConfig.SetLiteUi(value)));
    PushPostParamIfPresent<int>(pRequest, DeviceConfig::PowerLimitTag, SET_VALUE(deviceConfig.SetPowerLimit(value)));
    PushPostParamIfPresent<int>(pRequest, DeviceConfig::BrightnessTag, SET_VALUE(deviceConfig.SetBrightness(value)));

    #if SHOW_VU_METER
    PushPostParamIfPresent<bool>(pRequest, DeviceConfig::ShowVUMeterTag, SET_VALUE(effectManager.ShowVU(value)));
    #endif

    std::optional<CRGB> globalColor = {};
    std::optional<CRGB> secondColor = {};

    PushPostParamIfPresent<CRGB>(pRequest, DeviceConfig::GlobalColorTag, SET_VALUE(globalColor = value));
    PushPostParamIfPresent<CRGB>(pRequest, DeviceConfig::SecondColorTag, SET_VALUE(secondColor = value));

    deviceConfig.ApplyColorSettings(globalColor, secondColor,
                                    IsPostParamTrue(pRequest, DeviceConfig::ClearGlobalColorTag),
                                    IsPostParamTrue(pRequest, DeviceConfig::ApplyGlobalColorsTag));
}

// Set settings and return resulting config
void CWebServer::SetSettings(AsyncWebServerRequest * pRequest)
{
    debugV("SetSettings");

    SetSettingsIfPresent(pRequest);

    // We return the current config in response
    GetSettings(pRequest);
}

bool CWebServer::CheckAndGetSettingsEffect(AsyncWebServerRequest * pRequest, std::shared_ptr<LEDStripEffect> & effect, bool post)
{
    auto effectsLock = g_ptrSystem->GetEffectManager().LockEffects();

    // 400/404 instead of the empty 200 this used to send (which the UI then failed to parse as JSON)
    auto effectIndex = RequireEffectIndex(pRequest, "effectIndex", post);
    if (!effectIndex)
        return false;

    effect = g_ptrSystem->GetEffectManager().EffectsList()[*effectIndex];

    return true;
}

void CWebServer::GetEffectSettingSpecs(AsyncWebServerRequest * pRequest)
{
    std::shared_ptr<LEDStripEffect> effect;

    if (!CheckAndGetSettingsEffect(pRequest, effect))
        return;

    auto settingSpecs = effect->GetSettingSpecs();

    SendSettingSpecsResponse(pRequest, settingSpecs);
}

void CWebServer::SendEffectSettingsResponse(AsyncWebServerRequest * pRequest, std::shared_ptr<LEDStripEffect> & effect)
{
    auto response = std::make_unique<AsyncJsonResponse>();
    auto jsonObject = response->getRoot().to<JsonObject>();

    if (effect->SerializeSettingsToJSON(jsonObject))
    {
        AddCORSHeaderAndSendResponse(pRequest, response.release());
        return;
    }

    debugV("JSON response buffer overflow!");
    SendBufferOverflowResponse(pRequest);
}

void CWebServer::GetEffectSettings(AsyncWebServerRequest * pRequest)
{
    debugV("GetEffectSettings");

    std::shared_ptr<LEDStripEffect> effect;

    if (!CheckAndGetSettingsEffect(pRequest, effect))
        return;

    SendEffectSettingsResponse(pRequest, effect);
}

bool CWebServer::ApplyEffectSettings(AsyncWebServerRequest * pRequest, std::shared_ptr<LEDStripEffect> & effect)
{
    bool settingChanged = false;

    for (auto& settingSpecWrapper : effect->GetSettingSpecs())
    {
        const String& settingName = settingSpecWrapper.get().Name;
        settingChanged = PushPostParamIfPresent<String>(pRequest, settingName, [&](auto value) { return effect->SetSetting(settingName, value); })
            || settingChanged;
    }

    return settingChanged;
}

void CWebServer::SetEffectSettings(AsyncWebServerRequest * pRequest)
{
    debugV("SetEffectSettings");

    std::shared_ptr<LEDStripEffect> effect;

    if (!CheckAndGetSettingsEffect(pRequest, effect, true))
        return;

    if (ApplyEffectSettings(pRequest, effect))
        SaveEffectManagerConfig();

    SendEffectSettingsResponse(pRequest, effect);
}

// Validate and set one setting. If no validator is available in settingValidators for the setting, validation is skipped.
//   Requests containing more than one known setting are malformed and rejected.
void CWebServer::ValidateAndSetSetting(AsyncWebServerRequest * pRequest)
{
    String paramName;

    for (auto& settingSpecWrapper : LoadDeviceSettingSpecs())
    {
        auto& settingSpec = settingSpecWrapper.get();

        if (pRequest->hasParam(settingSpec.Name, true))
        {
            if (paramName.isEmpty())
                paramName = settingSpec.Name;
            else
            // We found multiple known settings in the request, which we don't allow
            {
                AddCORSHeaderAndSendBadRequest(pRequest, "Malformed request");
                return;
            }
        }
    }

    // No known setting in the request, so we can stop processing and go on with our business
    if (paramName.isEmpty())
    {
        AddCORSHeaderAndSendOKResponse(pRequest);
        return;
    }

    auto validator = settingValidators.find(paramName);
    if (validator != settingValidators.end())
    {
        const String &paramValue = pRequest->getParam(paramName, true)->value();
        bool isValid;
        String validationMessage;

        std::tie(isValid, validationMessage) = validator->second(paramValue);

        if (!isValid)
        {
            AddCORSHeaderAndSendBadRequest(pRequest, validationMessage);
            return;
        }
    }

    // Process the setting as per usual
    SetSettingsIfPresent(pRequest);
    AddCORSHeaderAndSendOKResponse(pRequest);
}

// Reset effect config, device config and/or the board itself
namespace
{
    struct ResetRequest
    {
        bool deviceConfig;
        bool effectsConfig;
    };

    void RemoveRequestedConfig(const ResetRequest& request)
    {
        if (request.deviceConfig)
        {
            debugI("Removing DeviceConfig");
            g_ptrSystem->GetDeviceConfig().RemovePersisted();
        }

        if (request.effectsConfig)
        {
            debugI("Removing EffectManager config");
            RemoveEffectManagerConfig();
        }
    }

    // Runs a requested reboot off the async_tcp task. That task sends the HTTP response, so the
    // 3 s wait used to block the very response it was meant to let through, and the reboot was
    // an uncaught exception (logged as a crash).
    void ResetTaskEntry(void * pv)
    {
        std::unique_ptr<ResetRequest> request(static_cast<ResetRequest *>(pv));

        // Flush pending writes and stop further ones, so nothing is rewritten after the
        // requested config removal below.
        g_ptrSystem->GetJSONWriter().FlushWrites(true);
        delay(3000);

        RemoveRequestedConfig(*request);

        debugW("Resetting device at API request!");
        delay(100);
        ESP.restart();
    }
}

void CWebServer::Reset(AsyncWebServerRequest * pRequest)
{
    bool boardResetRequested = IsPostParamTrue(pRequest, "board");
    ResetRequest request {
        IsPostParamTrue(pRequest, "deviceConfig"),
        IsPostParamTrue(pRequest, "effectsConfig")
    };

    AddCORSHeaderAndSendOKResponse(pRequest);

    if (!boardResetRequested)
    {
        RemoveRequestedConfig(request);
        return;
    }

    if (xTaskCreate(ResetTaskEntry, "reset", 4096, new ResetRequest(request), tskIDLE_PRIORITY + 1, nullptr) != pdPASS)
    {
        debugE("Could not start the reset task; restarting directly");
        RemoveRequestedConfig(request);
        ESP.restart();
    }
}

#endif  // ENABLE_WEBSERVER
