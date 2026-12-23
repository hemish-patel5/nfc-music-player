#pragma once

#include <Arduino.h>
#include "SdStorage.h"


struct DiscInfo
{
    int discId;
    String uid;
    String title;
    String file;
};


class ConfigService
{
public:
    ConfigService(SdStorage& storage);

    bool load(
        const String& path =
            "/config/config.json"
    );

    int indexByUid(const String& uid) const;

    int getVersion() const;

    int getDiscCount() const;

    const DiscInfo* discAt(int index) const;


private:
    static constexpr int MAX_DISCS = 20;

    SdStorage& _storage;

    DiscInfo _discs[MAX_DISCS];

    int _discCount;
    int _version;
};
