#include "ConfigService.h"

#include <ArduinoJson.h>


ConfigService::ConfigService(
    SdStorage& storage
)
    : _storage(storage),
      _discCount(0),
      _version(0)
{
}


bool ConfigService::load(
    const String& path
)
{
    Serial.println("[CONFIG] Loading configuration...");

    String json;

    if (!_storage.readFile(path, json))
    {
        Serial.println(
            "[CONFIG] ERROR: Could not read config"
        );

        return false;
    }


    JsonDocument document;

    DeserializationError error =
        deserializeJson(document, json);

    if (error)
    {
        Serial.print(
            "[CONFIG] JSON error: "
        );

        Serial.println(error.c_str());

        return false;
    }


    _version =
        document["version"] | 0;


    JsonArray discs =
        document["discs"].as<JsonArray>();

    _discCount = 0;


    for (JsonObject disc : discs)
    {
        if (_discCount >= MAX_DISCS)
        {
            Serial.println(
                "[CONFIG] Maximum disc count reached"
            );

            break;
        }


        DiscInfo& info =
            _discs[_discCount];


        info.discId =
            disc["disc_id"] | 0;

        info.uid =
            disc["uid"] | "";

        info.title =
            disc["title"] | "";

        info.file =
            disc["file"] | "";


        // Normalise UID
        info.uid.toUpperCase();


        _discCount++;
    }


    // The original card may still have the two old songs and three empty slots.
    const char* uids[] = {"048A1F2ACE2A81", "0463142ACE2A81", "04EEEE29CE2A81",
                          "0413F629CE2A81", "0448FD29CE2A81"};
    const char* titles[] = {"Snooze", "Saturn", "TWENTIES", "BIRDS OF A FEATHER", "Flatline"};
    const char* oldFiles[] = {"/music/Loser.mp3", "/music/TESLA.mp3", "", "", ""};
    bool legacy = _version == 1 && _discCount == 5;
    for (int i = 0; legacy && i < 5; ++i)
    {
        legacy = _discs[i].uid == uids[i] && _discs[i].file == oldFiles[i]
            && _storage.exists(String("/music/") + titles[i] + ".mp3");
    }
    if (legacy) Serial.println("[CONFIG] Using updated playlist in RAM");
    for (int i = 0; i < _discCount; ++i)
    {
        DiscInfo& info = _discs[i];
        if (legacy)
        {
            info.title = titles[i];
            info.file = "/music/" + info.title + ".mp3";
        }
        Serial.printf("[DISC] %d %s -> %s\n", info.discId,
                      info.uid.c_str(), info.file.c_str());
    }
    Serial.print("[CONFIG] Version: ");

    Serial.println(_version);


    Serial.print(
        "[CONFIG] Loaded discs: "
    );

    Serial.println(_discCount);


    return true;
}


int ConfigService::indexByUid(const String& uid) const
{
    String searchUid = uid;

    searchUid.toUpperCase();


    for (int i = 0; i < _discCount; i++)
    {
        if (_discs[i].uid == searchUid)
        {
            return i;
        }
    }


    return -1;
}


const DiscInfo* ConfigService::discAt(int index) const
{
    return index >= 0 && index < _discCount ? &_discs[index] : nullptr;
}

int ConfigService::getVersion() const
{
    return _version;
}


int ConfigService::getDiscCount() const
{
    return _discCount;
}
