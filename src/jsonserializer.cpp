//+--------------------------------------------------------------------------
//
// File:        jsonserializer.cpp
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
//   Implementations for some of the functions declared in jsonserializer.h
//
// History:     Apr-18-2023         Rbergen     Created
//---------------------------------------------------------------------------

#include "globals.h"

#include <FS.h>
#include <functional>
#include <memory>
#include <SPIFFS.h>

#include "jsonserializer.h"
#include "systemcontainer.h"
#include "taskmgr.h"

#if USE_PSRAM

    struct JsonPsramAllocator : ArduinoJson::Allocator
    {
        void* allocate(size_t size) override
        {
            return ps_malloc(size);
        }

        void deallocate(void* pointer) override
        {
            free(pointer);
        }

        void* reallocate(void* ptr, size_t new_size) override {
            return ps_realloc(ptr, new_size);
        }
    };

    JsonDocument CreateJsonDocument()
    {
        static auto jsonPsramAllocator = JsonPsramAllocator();

        return JsonDocument(&jsonPsramAllocator);
    }

#else

    JsonDocument CreateJsonDocument()
    {
        return JsonDocument();
    }

#endif

// SetIfNotOverflowed
//
// This function attempts to set the content of a JsonObject from a JsonDocument, provided the document
// has not overflowed. It takes three parameters:
// - A reference to a JsonDocument (jsonDoc).
// - A reference to a JsonObject (jsonObject).
// - An optional C-string (location) that indicates the location in the code where the function is called.
//
// If the JsonDocument has overflowed, the function logs an error message (including the location if provided)
// and returns false. If the document has not overflowed, the function sets the JsonObject's content to the
// document's content and returns true.

bool SetIfNotOverflowed(JsonDocument& jsonDoc, JsonObject& jsonObject, const char* location)
{
    if (jsonDoc.overflowed())
    {
        if (location)
            debugE("JSON document overflowed at: %s", location);
        else
            debugE("JSON document overflowed");

        return false;
    }

    return jsonObject.set(jsonDoc.as<JsonObjectConst>());
}

namespace ArduinoJson
{
    bool Converter<CRGB>::toJson(const CRGB& color, JsonVariant dst)
    {
        return dst.set(toUint32(color));
    }

    CRGB Converter<CRGB>::fromJson(JsonVariantConst src)
    {
        return CRGB(src.as<uint32_t>());
    }

    bool Converter<CRGB>::checkJson(JsonVariantConst src)
    {
        return src.is<uint32_t>();
    }

    bool Converter<CRGBPalette16>::toJson(const CRGBPalette16& palette, JsonVariant dst)
    {
        auto doc = CreateJsonDocument();

        JsonArray colors = doc.to<JsonArray>();

        for (auto& color: palette.entries)
            colors.add(color);

        return dst.set(doc);
    }

    CRGBPalette16 Converter<CRGBPalette16>::fromJson(JsonVariantConst src)
    {
        CRGB colors[16] = {};       // zeroed: a short array leaves the rest black, not garbage
        size_t colorIndex = 0;

        JsonArrayConst componentsArray = src.as<JsonArrayConst>();
        for (JsonVariantConst value : componentsArray)
        {
            if (colorIndex >= std::size(colors))
                break;              // never write past the 16 entries
            colors[colorIndex++] = value.as<CRGB>();
        }

        return CRGBPalette16(colors);
    }

    bool Converter<CRGBPalette16>::checkJson(JsonVariantConst src)
    {
        return src.is<JsonArrayConst>() && src.as<JsonArrayConst>().size() == 16;
    }
}

struct JSONWriter::WriterEntry
{
    std::atomic_bool flag = false;
    std::function<void()> writer;

    explicit WriterEntry(std::function<void()> writer) :
        writer(std::move(writer))
    {}
};

JSONWriter::JSONWriter() {}
JSONWriter::~JSONWriter() {}

bool BoolFromText(const String& text)
{
    return text == "true" || strtol(text.c_str(), nullptr, 10);
}

static String TempFileName(const String & fileName)   { return fileName + ".tmp"; }
static String BackupFileName(const String & fileName) { return fileName + ".bak"; }

void RecoverInterruptedWrite(const String & fileName)
{
    const String tempName   = TempFileName(fileName);
    const String backupName = BackupFileName(fileName);

    if (SPIFFS.exists(fileName))
    {
        // The real file is only ever created by a rename of a verified .tmp, so it is complete.
        // Anything else is left over from an interrupted write.
        if (SPIFFS.exists(tempName))
            SPIFFS.remove(tempName);
        if (SPIFFS.exists(backupName))
            SPIFFS.remove(backupName);
        return;
    }

    if (SPIFFS.exists(tempName))
    {
        debugW("Recovering %s from its new copy after an interrupted write", fileName.c_str());
        if (SPIFFS.rename(tempName, fileName))
            SPIFFS.remove(backupName);
        else
            debugE("Could not rename %s to %s", tempName.c_str(), fileName.c_str());
        return;
    }

    if (SPIFFS.exists(backupName))
    {
        debugW("Restoring %s from its backup after an interrupted write", fileName.c_str());
        if (!SPIFFS.rename(backupName, fileName))
            debugE("Could not rename %s to %s", backupName.c_str(), fileName.c_str());
    }
}

bool WriteFileAtomically(const String & fileName, const std::function<size_t(fs::File&)>& writeContent, size_t expectedSize)
{
    const String tempName   = TempFileName(fileName);
    const String backupName = BackupFileName(fileName);

    // Settle any earlier interrupted write first, so the steps below start from a clean state
    RecoverInterruptedWrite(fileName);

    SPIFFS.remove(tempName);
    File file = SPIFFS.open(tempName, FILE_WRITE);

    if (!file)
    {
        debugE("Unable to open file %s for writing!", tempName.c_str());
        return false;
    }

    size_t bytesWritten = writeContent(file);
    file.flush();
    bool writeError = file.getWriteError() != 0;
    file.close();

    debugI("Number of bytes written to file %s: %zu", fileName.c_str(), bytesWritten);

    // A short write (e.g. SPIFFS full) must not replace a good file
    if (writeError || bytesWritten == 0 || (expectedSize && bytesWritten != expectedSize))
    {
        debugE("Unable to write %s (wrote %zu of %zu bytes)%s", fileName.c_str(), bytesWritten, expectedSize, writeError ? ", write error" : "");
        SPIFFS.remove(tempName);
        return false;
    }

    // SPIFFS can't rename onto an existing name, and remove() frees pages one at a time (a power
    // cut can leave a truncated file). Moving the old copy aside with a rename keeps a complete
    // copy on flash at every step.
    if (SPIFFS.exists(fileName) && !SPIFFS.rename(fileName, backupName))
    {
        debugE("Could not move %s aside; keeping it", fileName.c_str());
        SPIFFS.remove(tempName);
        return false;
    }

    if (!SPIFFS.rename(tempName, fileName))
    {
        debugE("Could not rename %s to %s; restoring the previous copy", tempName.c_str(), fileName.c_str());
        SPIFFS.rename(backupName, fileName);
        return false;
    }

    SPIFFS.remove(backupName);
    return true;
}

bool LoadJSONFile(const String & fileName, JsonDocument& jsonDoc)
{
    bool jsonReadSuccessful = false;

    RecoverInterruptedWrite(fileName);

    File file = SPIFFS.open(fileName);

    if (file)
    {
        if (file.size() > 0)
        {
            debugI("Attempting to read JSON file %s", fileName.c_str());

            DeserializationError error = deserializeJson(jsonDoc, file);

            if (error == DeserializationError::NoMemory)
            {
                debugW("Out of memory reading JSON from file %s", fileName.c_str());
            }
            else if (error == DeserializationError::Ok)
            {
                jsonReadSuccessful = true;
            }
            else
            {
                debugW("Error with code %d occurred while deserializing JSON from file %s", to_value(error.code()), fileName.c_str());
            }
        }

        file.close();
    }

    return jsonReadSuccessful;
}

bool SaveToJSONFile(const String & fileName, IJSONSerializable& object)
{
    auto jsonDoc = CreateJsonDocument();
    auto jsonObject = jsonDoc.to<JsonObject>();

    if (!object.SerializeToJSON(jsonObject))
    {
        debugE("Could not serialize object to JSON, skipping write to %s!", fileName.c_str());
        return false;
    }

    // Written to a temporary file and renamed into place, so a power cut mid-write can't leave
    // a truncated or missing config (it used to remove the old file first, then write).
    return WriteFileAtomically(fileName, [&](File& file) { return serializeJson(jsonDoc, file); }, measureJson(jsonDoc));
}

bool RemoveJSONFile(const String & fileName)
{
    SPIFFS.remove(TempFileName(fileName));
    SPIFFS.remove(BackupFileName(fileName));
    return SPIFFS.remove(fileName);
}

size_t JSONWriter::RegisterWriter(const std::function<void()>& writer)
{
    // Add a writer to the collection. Returns the index of the added writer, for use with FlagWriter()

    // Add the writer with its flag unset
    writers.push_back(std::make_shared<WriterEntry>(writer));
    return writers.size() - 1;
}

void JSONWriter::FlagWriter(size_t index)
{
    // Flag a writer for invocation and wake up the task that calls them

    // Check if we received a valid writer index
    if (index >= writers.size())
        return;

    writers[index]->flag.store(true);
    latestFlagMs.store(millis());

    g_ptrSystem->GetTaskManager().NotifyJSONWriterThread();
}

void JSONWriter::FlushWrites(bool halt)
{
    // Flush pending writes now

    flushRequested.store(true);
    haltWrites.store(halt);

    g_ptrSystem->GetTaskManager().NotifyJSONWriterThread();
}

// JSONWriterTaskEntry
//
// Invoke functions that write serialized JSON objects to SPIFFS at request, with some delay
void IRAM_ATTR JSONWriterTaskEntry(void *)
{
    for(;;)
    {
        TickType_t notifyWait = portMAX_DELAY;

        for (;;)
        {
            // Wait until we're woken up by a writer being flagged, or until we've reached the hold point
            ulTaskNotifyTake(pdTRUE, notifyWait);

            if (!g_ptrSystem->HasJSONWriter())
                continue;

            auto& jsonWriter = g_ptrSystem->GetJSONWriter();

            // If a flush was requested then we execute pending writes now
            if (jsonWriter.flushRequested.load())
            {
                jsonWriter.flushRequested.store(false);
                break;
            }

            // If writes are halted, we don't do anything
            if (jsonWriter.haltWrites.load())
                continue;

            unsigned long holdUntil = jsonWriter.latestFlagMs.load() + JSON_WRITER_DELAY;
            unsigned long now = millis();
            if (now >= holdUntil)
                break;

            notifyWait = pdMS_TO_TICKS(holdUntil - now);
        }

        for (auto &entryPtr : g_ptrSystem->GetJSONWriter().writers)
        {
            auto& entry = *entryPtr;
            // Unset flag before we do the actual write. This makes that we don't miss another flag raise if it happens while reading
            if (entry.flag.exchange(false))
                entry.writer();
        }
    }
}

uint32_t toUint32(const CRGB& color)
{
    return (uint32_t)((color.r << 16) | (color.g << 8) | color.b);
}
