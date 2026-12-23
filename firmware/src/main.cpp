#include <Arduino.h>
#include <SPI.h>

#include "Pins.h"
#include "AppConfig.h"

#include "SdStorage.h"
#include "ConfigService.h"
#include "NfcReader.h"
#include "AudioPlayer.h"
#include "RotaryEncoder.h"


// =====================================
// Services
// =====================================

SdStorage storage(
    Pins::SD_CS,
    Pins::SPI_SCK,
    Pins::SPI_MISO,
    Pins::SPI_MOSI
);


ConfigService config(
    storage
);


NfcReader nfc(
    Pins::RFID_CS,
    Pins::RFID_RST
);


AudioPlayer audio(
    Pins::I2S_BCLK,
    Pins::I2S_LRC,
    Pins::I2S_DOUT
);


RotaryEncoder encoder(
    Pins::ENCODER_CLK,
    Pins::ENCODER_DT,
    Pins::ENCODER_SW
);


// =====================================
// State
// =====================================

String lastUid = "";

int volume = AppConfig::DEFAULT_VOLUME;

int nextIndex = 0;
int remaining = 0;
bool ready = false;

void playNext()
{
    // Count each slot once, even if its file is missing.
    while (remaining > 0)
    {
        const DiscInfo* next = config.discAt(nextIndex);
        nextIndex = (nextIndex + 1) % config.getDiscCount();
        --remaining;
        if (next && next->file.length() && audio.play(next->file))
        {
            lastUid = next->uid;
            return;
        }
    }
    lastUid = "";
    Serial.println("[PLAYER] Playlist finished");
}


// =====================================
// Setup
// =====================================

void setup()
{
    Serial.begin(115200);

    delay(1000);


    Serial.println();
    Serial.println(
        "================================"
    );

    Serial.println(
        "       NFC MUSIC PLAYER"
    );

    Serial.println(
        "================================"
    );

    Serial.println();


    // =================================
    // SPI
    // =================================

    pinMode(
        Pins::SD_CS,
        OUTPUT
    );

    pinMode(
        Pins::RFID_CS,
        OUTPUT
    );


    digitalWrite(
        Pins::SD_CS,
        HIGH
    );

    digitalWrite(
        Pins::RFID_CS,
        HIGH
    );


    SPI.begin(
        Pins::SPI_SCK,
        Pins::SPI_MISO,
        Pins::SPI_MOSI
    );


    delay(100);


    // =================================
    // Encoder
    // =================================

    Serial.println(
        "[BOOT] Encoder"
    );

    encoder.begin();

    Serial.println(
        "[ OK ] Encoder"
    );


    // =================================
    // SD
    // =================================

    Serial.println(
        "[BOOT] SD"
    );


    bool mounted = storage.begin();
    for (int retry = 1; !mounted && retry <= 2; ++retry)
    {
        Serial.println("[SD] Retrying mount...");
        delay(500);
        mounted = storage.begin();
    }
    if (!mounted)
    {
        Serial.println(
            "[FAIL] SD"
        );

        return;
    }


    Serial.println(
        "[ OK ] SD"
    );
    storage.listDirectory("/music");


    // =================================
    // Config
    // =================================

    Serial.println(
        "[BOOT] Config"
    );


    if (!config.load())
    {
        Serial.println(
            "[FAIL] Config"
        );

        return;
    }


    Serial.println(
        "[ OK ] Config"
    );


    // =================================
    // NFC
    // =================================

    Serial.println(
        "[BOOT] NFC"
    );

    nfc.begin();

    Serial.println(
        "[ OK ] NFC"
    );


    // =================================
    // Audio
    // =================================

    Serial.println(
        "[BOOT] Audio"
    );


    if (!audio.begin())
    {
        Serial.println(
            "[FAIL] Audio"
        );

        return;
    }


    // Initial volume
    audio.setVolume(volume);
    ready = true;


    Serial.println(
        "[ OK ] Audio"
    );


    Serial.print(
        "[VOLUME] "
    );

    Serial.printf("%d / %d\n", volume, AppConfig::MAX_VOLUME);


    Serial.println();
    Serial.println(
        "================================"
    );

    Serial.println(
        "          SYSTEM READY"
    );

    Serial.println(
        "================================"
    );

    Serial.println();

    Serial.println(
        "Scan an NFC disc..."
    );
}


// =====================================
// Main loop
// =====================================

void loop()
{
    if (!ready)
    {
        delay(100);
        return;
    }
    // =================================
    // AUDIO
    // =================================

    // Very important:
    // this must run constantly
    const bool wasPlaying = audio.isPlaying();
    audio.update();
    if (wasPlaying && !audio.isPlaying())
    {
        playNext();
    }


    // =================================
    // ENCODER
    // =================================

    EncoderEvent event =
        encoder.update();


    switch (event)
    {
        // -----------------------------
        // Volume up
        // -----------------------------

        case EncoderEvent::CLOCKWISE:
        {
            if (volume < AppConfig::MAX_VOLUME)
            {
                volume++;
            }


            audio.setVolume(volume);


            Serial.print(
                "[VOLUME] "
            );

            Serial.print(volume);

            Serial.println(
                " / 20"
            );

            break;
        }


        // -----------------------------
        // Volume down
        // -----------------------------

        case EncoderEvent::COUNTER_CLOCKWISE:
        {
            if (volume > AppConfig::MIN_VOLUME)
            {
                volume--;
            }


            audio.setVolume(volume);


            Serial.print(
                "[VOLUME] "
            );

            Serial.print(volume);

            Serial.println(
                " / 20"
            );

            break;
        }


        // -----------------------------
        // Play / Pause
        // -----------------------------

        case EncoderEvent::BUTTON_PRESSED:
        {
            audio.togglePause();


            if (audio.isPlaying())
            {
                if (audio.isPaused())
                {
                    Serial.println(
                        "[PLAYER] PAUSED"
                    );
                }
                else
                {
                    Serial.println(
                        "[PLAYER] PLAYING"
                    );
                }
            }


            break;
        }


        case EncoderEvent::NONE:
            break;
    }


    // =================================
    // NFC
    // =================================

    String uid;


    if (!nfc.readUid(uid))
    {
        return;
    }


    Serial.println();
    Serial.println(
        "------------------------------"
    );


    Serial.print(
        "[NFC] UID: "
    );

    Serial.println(uid);


    // =================================
    // Same disc protection
    // =================================

    if (uid == lastUid)
    {
        Serial.println(
            "[NFC] Same disc already selected"
        );

        Serial.println(
            "------------------------------"
        );

        return;
    }


    // =================================
    // Config lookup
    // =================================

    const int index = config.indexByUid(uid);
    if (index < 0)
    {
        Serial.println(
            "[DISC] Unknown NFC disc"
        );

        Serial.println(
            "------------------------------"
        );

        return;
    }


    const DiscInfo& disc = *config.discAt(index);
    Serial.print("[DISC] Disc #: ");

    Serial.println(
        disc.discId
    );


    if (disc.file.length() == 0)
    {
        Serial.println(
            "[DISC] No song assigned"
        );

        Serial.println(
            "------------------------------"
        );

        return;
    }


    Serial.print(
        "[DISC] Title: "
    );

    Serial.println(
        disc.title
    );


    Serial.print(
        "[DISC] File: "
    );

    Serial.println(
        disc.file
    );


    // =================================
    // Check MP3
    // =================================

    if (!storage.exists(
        disc.file
    ))
    {
        Serial.println(
            "[FAIL] MP3 missing"
        );

        Serial.println(
            "------------------------------"
        );

        return;
    }


    // =================================
    // Play song
    // =================================

    Serial.println(
        "[PLAYER] Starting..."
    );


    if (audio.play(
        disc.file
    ))
    {
        lastUid = uid;
        const int count = config.getDiscCount();
        nextIndex = (index + 1) % count;
        remaining = count - 1;

        Serial.println(
            "[PLAYER] PLAYING"
        );
    }
    else
    {
        lastUid = "";
        remaining = 0;
        Serial.println("[PLAYER] Failed");
    }


    Serial.println(
        "------------------------------"
    );
}
