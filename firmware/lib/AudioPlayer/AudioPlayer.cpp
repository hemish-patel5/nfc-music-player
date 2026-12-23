#include "AudioPlayer.h"
#include "../../include/AppConfig.h"

#include <SD.h>


AudioPlayer::AudioPlayer(
    int bclkPin,
    int lrcPin,
    int dataPin
)
    : _bclkPin(bclkPin),
      _lrcPin(lrcPin),
      _dataPin(dataPin),
      _mp3(nullptr),
      _file(nullptr),
      _output(nullptr),
      _initialised(false),
      _paused(false),
      _volume(AppConfig::DEFAULT_VOLUME)
{
}


// =====================================
// Begin
// =====================================

bool AudioPlayer::begin()
{
    Serial.println(
        "[AUDIO] Initialising I2S..."
    );

    _output = new AudioOutputI2S();

    if (_output == nullptr)
    {
        Serial.println(
            "[AUDIO] Failed to create output"
        );

        return false;
    }


    _output->SetPinout(
        _bclkPin,
        _lrcPin,
        _dataPin
    );


    // MAX98357A mono output
    _output->SetOutputModeMono(true);


    _mp3 = new AudioGeneratorMP3();

    if (_mp3 == nullptr)
    {
        Serial.println(
            "[AUDIO] Failed to create MP3 decoder"
        );

        return false;
    }


    _initialised = true;


    // Apply starting volume
    setVolume(_volume);


    Serial.println(
        "[AUDIO] Ready"
    );

    return true;
}


// =====================================
// Play
// =====================================

bool AudioPlayer::play(
    const String& filename
)
{
    if (!_initialised)
    {
        Serial.println(
            "[AUDIO] Not initialised"
        );

        return false;
    }


    // Stop previous song
    stop();
    setVolume(_volume);


    if (!SD.exists(filename))
    {
        Serial.print(
            "[AUDIO] File not found: "
        );

        Serial.println(filename);

        return false;
    }


    Serial.print(
        "[AUDIO] Opening: "
    );

    Serial.println(filename);


    _file = new AudioFileSourceSD(
        filename.c_str()
    );


    if (_file == nullptr)
    {
        Serial.println(
            "[AUDIO] Failed to create file source"
        );

        return false;
    }


    if (!_mp3->begin(
        _file,
        _output
    ))
    {
        Serial.println(
            "[AUDIO] MP3 start failed"
        );

        delete _file;

        _file = nullptr;

        return false;
    }


    _paused = false;


    Serial.println(
        "[AUDIO] Playback started"
    );

    return true;
}


// =====================================
// Stop
// =====================================

void AudioPlayer::stop()
{
    if (_mp3 != nullptr)
    {
        if (_mp3->isRunning())
        {
            _mp3->stop();
        }
    }

    if (_file != nullptr)
    {
        delete _file;
        _file = nullptr;
    }

    _paused = false;
}

// =====================================
// Update
// =====================================

void AudioPlayer::update()
{
    if (_mp3 == nullptr)
    {
        return;
    }


    if (_paused)
    {
        // Do not feed more MP3 data while paused
        return;
    }


    if (_mp3->isRunning())
    {
        if (!_mp3->loop())
        {
            _mp3->stop();

            Serial.println(
                "[AUDIO] Song finished"
            );


            if (_file != nullptr)
            {
                delete _file;

                _file = nullptr;
            }
        }
    }
}


// =====================================
// Pause
// =====================================

void AudioPlayer::pause()
{
    if (_mp3 == nullptr)
    {
        return;
    }

    if (!_mp3->isRunning())
    {
        return;
    }

    if (_paused)
    {
        return;
    }

    // Stop advancing the MP3 decoder
    _paused = true;

    if (_output != nullptr)
    {
        // Mute first
        _output->SetGain(0.0f);

        // Push silence through the remaining DMA buffer
        _output->flush();

        // Completely stop the I2S peripheral
        _output->stop();
    }

    Serial.println(
        "[AUDIO] Paused"
    );
}


// =====================================
// Resume
// =====================================

void AudioPlayer::resume()
{
    if (_mp3 == nullptr)
    {
        return;
    }

    if (!_mp3->isRunning())
    {
        return;
    }

    if (!_paused)
    {
        return;
    }

    if (_output != nullptr)
    {
        // Restart I2S
        if (!_output->begin())
        {
            Serial.println(
                "[AUDIO] ERROR: Could not restart I2S"
            );

            return;
        }

        setVolume(_volume);
    }

    _paused = false;

    Serial.println(
        "[AUDIO] Resumed"
    );
}


// =====================================
// Toggle pause
// =====================================

void AudioPlayer::togglePause()
{
    if (!isPlaying())
    {
        Serial.println(
            "[AUDIO] Nothing playing"
        );

        return;
    }


    if (_paused)
    {
        resume();
    }
    else
    {
        pause();
    }
}


// =====================================
// Status
// =====================================

bool AudioPlayer::isPlaying() const
{
    if (_mp3 == nullptr)
    {
        return false;
    }

    return _mp3->isRunning();
}


bool AudioPlayer::isPaused() const
{
    return _paused;
}


// =====================================
// Volume
// =====================================

void AudioPlayer::setVolume(
    int volume
)
{
    _volume = constrain(volume, AppConfig::MIN_VOLUME, AppConfig::MAX_VOLUME);


    if (_output == nullptr)
    {
        return;
    }


    // Digital amplitude: 18 of 20 requests 0.90 gain.
    const float gain = static_cast<float>(_volume) / AppConfig::MAX_VOLUME;
    _output->SetGain(gain);
}


int AudioPlayer::getVolume() const
{
    return _volume;
}
