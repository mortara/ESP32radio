#include "vs1053.hpp"
#include "lock.hpp"
#include <radio_logic.h>

void VS1053Player::Setup()
{
    pmLogging.LogLn("Creating vs1053 object");

    _lock = xSemaphoreCreateMutex();

    // Hardware SPI on purpose. The software SPI of Adafruit BusIO changes its
    // pins by reading and writing back the whole GPIO output register. Done
    // from the audio task, that takes back pin changes the main loop makes at
    // the same moment on the other core: the frequency display got corrupted
    // data while a stream played.
    SPI.begin(Pins::VS1053_CLK, Pins::VS1053_MISO, Pins::VS1053_MOSI);

    _player = new Adafruit_VS1053_FilePlayer(Pins::VS1053_RESET, Pins::VS1053_MP3_CS, Pins::VS1053_XDCS,
                                             Pins::VS1053_DREQ, Pins::VS1053_SD_CS);
    _active = _player->begin();
    if(!_active)
        pmLogging.LogLn("Couldn't find VS1053, do you have the right pins defined?");

    // Nothing plays yet
    powerDown();
}

// 0xFFFF in the volume register switches the analog drivers off, clock
// multiplier 1.0x lets the digital part run at the crystal frequency only.
void VS1053Player::powerDown()
{
    if(_player == nullptr || !_active)
        return;

    _player->sciWrite(VS1053_REG_VOLUME, 0xFFFF);
    _player->sciWrite(VS1053_REG_CLOCKF, 0x0000);
}

void VS1053Player::powerUp()
{
    if(_player == nullptr || !_active)
        return;

    // 3.0x, as set by the library after a reset. The chip needs a moment
    // until the clock is stable.
    _player->sciWrite(VS1053_REG_CLOCKF, 0x6000);
    delay(5);
}

void VS1053Player::Begin()
{
    pmLogging.LogLn("starting vs1053");

    {
        Lock lock(_lock);
        powerUp();
    }

    _playing = true;
    SetVolume(_volume);
}

void VS1053Player::End()
{
    pmLogging.LogLn("stopping vs1053");
    _playing = false;

    if(_player == nullptr)
        return;

    Lock lock(_lock);
    powerDown();
}

void VS1053Player::DisplayInfo()
{
    if(_player == nullptr)
        return;

    Lock lock(_lock);
    pmLogging.LogLn("VS1053:");
    pmLogging.LogLn("Active = " + String(_active));
    pmLogging.LogLn("Mode = " + String(_player->sciRead(VS1053_REG_MODE)));
    pmLogging.LogLn("Stat = " + String(_player->sciRead(VS1053_REG_STATUS)));
    pmLogging.LogLn("ClkF = " + String(_player->sciRead(VS1053_REG_CLOCKF)));
    pmLogging.LogLn("Vol. = " + String(_player->sciRead(VS1053_REG_VOLUME)));
}

void VS1053Player::SetVolume(uint8_t vol)
{
    _volume = vol;

    // While stopped the chip stays muted; Begin() applies the volume
    if(_player == nullptr || !_playing)
        return;

    Lock lock(_lock);
    _player->setVolume(vol, vol);
}

void VS1053Player::ChangeVolume(int steps)
{
    if(steps == 0)
        return;

    int vol = RadioLogic::ClampInt((int)_volume - steps, 0, QuietestVolume);

    if(vol != _volume)
        SetVolume((uint8_t)vol);
}

bool VS1053Player::PlayData(uint8_t *data, uint8_t size)
{
    if(_player == nullptr || size == 0)
        return false;

    Lock lock(_lock);

    if(!_player->readyForData())
        return false;

    _player->playData(data, size);
    return true;
}

void VS1053Player::Beep()
{
    if(_player == nullptr || !_active)
        return;

    pmLogging.LogLn("Beep!");

    Lock lock(_lock);

    // The sine test resets the chip, so the volume has to be restored afterwards
    _player->sineTest(0x44, 500);
    _player->reset();

    if(_playing)
        _player->setVolume(_volume, _volume);
    else
        powerDown();
}

VS1053Player MP3Player;
