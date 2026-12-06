#pragma once

//+--------------------------------------------------------------------------
//
// File:        websocketserver.h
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
//   Server class that optionally registers one or more web sockets with the
//   on-board webserver to allow interactions with web clients that include
//   messages being pushed from server to client.
//
// History:     Dec-21-2023         Rbergen     Created
//---------------------------------------------------------------------------

#include "globals.h"

#if WEB_SOCKETS_ANY_ENABLED

#include "effectmanager.h"
#include "webserver.h"

class WebSocketServer : public IEffectEventListener
{
    AsyncWebSocket _colorDataSocket;
    AsyncWebSocket _effectChangeSocket;
    static constexpr size_t _maxColorNumberLen = sizeof(NAME_OF(16777215)) - 1; // (uint32_t)CRGB(255,255,255) == 16777215
    static constexpr size_t _maxCountLen = sizeof(NAME_OF(4294967295)) - 1;     // SIZE_MAX == 4294967295

public:

    WebSocketServer(CWebServer& webServer) :
        _colorDataSocket("/ws/frames"),
        _effectChangeSocket("/ws/effects")
    {
        #if COLORDATA_WEB_SOCKET_ENABLED
        // The live preview streams every frame, which is the expensive part of the UI: don't accept
        // new preview connections while the lite web UI is enabled.
        _colorDataSocket.setFilter([](AsyncWebServerRequest *) { return !CWebServer::IsLiteUi(); });
        // A preview client whose queue is full skips frames instead of being disconnected, so
        // SendColorData can offer every frame to every client (see there).
        _colorDataSocket.onEvent([](AsyncWebSocket *, AsyncWebSocketClient * client, AwsEventType type, void *, uint8_t *, size_t)
        {
            if (type == WS_EVT_CONNECT)
                client->setCloseClientOnQueueFull(false);
        });
        webServer.AddWebSocket(_colorDataSocket);
        #endif

        #if EFFECTS_WEB_SOCKET_ENABLED
        webServer.AddWebSocket(_effectChangeSocket);
        #endif
    }

    void CleanupClients()
    {
        _colorDataSocket.cleanupClients();
        _effectChangeSocket.cleanupClients();
    }

    bool HaveColorDataClients()
    {
        return _colorDataSocket.count() > 0;
    }

    // Send the color data for an array of leds of indicated length. Each client gets the frame if its
    // queue has room; a slow one skips it (it doesn't close: see the constructor). This used to skip
    // the frame for every client whenever any one of them was full, so one slow tab froze them all.
    void SendColorData(CRGB* leds, size_t count)
    {
        if (!HaveColorDataClients() || leds == nullptr || count == 0)
            return;

        _colorDataSocket.binaryAll((uint8_t *)leds, count * sizeof(CRGB));
    }

    // Effect events go to every client: they are small and rare, and skipping one leaves a client's view
    // wrong until its next poll. They used to be dropped for all clients whenever any one was full. A
    // client that does fill its queue is closed by the library, and the UI reconnects or falls back to polling.

    void OnCurrentEffectChanged(size_t currentEffectIndex) override
    {
        _effectChangeSocket.textAll(str_sprintf("{\"currentEffectIndex\":%zu}", currentEffectIndex));
    }

    void OnEffectListDirty() override
    {
        _effectChangeSocket.textAll("{\"effectListDirty\":true}");
    }

    void OnEffectEnabledStateChanged(size_t effectIndex, bool newState) override
    {
        _effectChangeSocket.textAll(str_sprintf("{\"effectsEnabledState\":[{\"index\":%zu,\"enabled\":%s}]}", effectIndex, newState ? "true" : "false"));
    }

    // Firmware upload state for the web UI: {"update":{"active":true,"progress":42}}. Sent on start, on each
    // whole-percent step and at the end or on error (about 100 small messages per upload).
    void SendUpdateProgress(bool active, int progress, const char *error = nullptr)
    {
        if (error)
            _effectChangeSocket.textAll(str_sprintf("{\"update\":{\"active\":false,\"error\":\"%s\"}}", error));
        else
            _effectChangeSocket.textAll(str_sprintf("{\"update\":{\"active\":%s,\"progress\":%d}}", active ? "true" : "false", progress));
    }

    void OnIntervalChanged(uint interval) override
    {
        _effectChangeSocket.textAll(str_sprintf("{\"interval\":%u}", interval));
    }
};
#endif // WEB_SOCKETS_ANY_ENABLED
