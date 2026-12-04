#pragma once

//+--------------------------------------------------------------------------
//
// File:        jsonserializer.h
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
//    Declares classes for JSON (de)serialization of selected
//    properties of selected classes
//
// History:     Mar-29-2023         Rbergen      Created for NightDriverStrip
//
//---------------------------------------------------------------------------

#include "globals.h"

#include <ArduinoJson.h>
#include <atomic>
#include <functional>
#include <memory>
#include <vector>

template <class E>
constexpr auto to_value(E e) noexcept
{
	return static_cast<std::underlying_type_t<E>>(e);
}

JsonDocument CreateJsonDocument();

bool SetIfNotOverflowed(JsonDocument& jsonDoc, JsonObject& jsonObject, const char* location = nullptr);

uint32_t toUint32(const CRGB& color);

namespace ArduinoJson
{
    template <>
    struct Converter<CRGB>
    {
        static bool toJson(const CRGB& color, JsonVariant dst);
        static CRGB fromJson(JsonVariantConst src);
        static bool checkJson(JsonVariantConst src);
    };

    inline bool canConvertFromJson(JsonVariantConst src, const CRGB&)
    {
        return Converter<CRGB>::checkJson(src);
    }

    template <>
    struct Converter<CRGBPalette16>
    {
        static bool toJson(const CRGBPalette16& palette, JsonVariant dst);
        static CRGBPalette16 fromJson(JsonVariantConst src);
        static bool checkJson(JsonVariantConst src);
    };

    inline bool canConvertFromJson(JsonVariantConst src, const CRGBPalette16&)
    {
        return Converter<CRGBPalette16>::checkJson(src);
    }
}

bool BoolFromText(const String& text);
bool LoadJSONFile(const String & fileName, JsonDocument& jsonDoc);
bool SaveToJSONFile(const String & fileName, IJSONSerializable& object);
bool RemoveJSONFile(const String & fileName);

namespace fs { class File; }

// Crash-safe file replacement: writes to "<fileName>.tmp", and only when that succeeded removes
// the old file and renames the new one into place. writeContent returns the number of bytes it
// wrote; 0 counts as failure. If power is lost between the remove and the rename, the next
// RecoverInterruptedWrite (called by LoadJSONFile and other readers) finishes the job.
bool WriteFileAtomically(const String & fileName, const std::function<size_t(fs::File&)>& writeContent);

// If fileName is missing but its ".tmp" is present, a write was interrupted after the old file
// was removed: rename the complete .tmp into place. Otherwise drops any stale .tmp.
void RecoverInterruptedWrite(const String & fileName);

#define JSON_WRITER_DELAY 3000

class JSONWriter
{
    // We allow the main JSON Writer task entry point function to access private members
    friend void JSONWriterTaskEntry(void *);

  private:

    struct WriterEntry;

    std::vector<std::shared_ptr<WriterEntry>> writers;
    std::atomic_ulong        latestFlagMs;
    std::atomic_bool         flushRequested;
    std::atomic_bool         haltWrites;

  public:
    JSONWriter();
    ~JSONWriter();

    // Add a writer to the collection. Returns the index of the added writer, for use with FlagWriter()
    size_t RegisterWriter(const std::function<void()>& writer);

    // Flag a writer for invocation and wake up the task that calls them
    void FlagWriter(size_t index);

    // Flush pending writes now
    void FlushWrites(bool halt = false);
};
