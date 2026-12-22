#include <Arduino.h>
#include "player.hpp"

#ifndef AUXPLAYER_H
#define AUXPLAYER_H

class AuxPlayerClass : public Player
{
    public:
        uint8_t Start() override { return 0; }
        void Stop() override {}
        void Loop() override {}
        void HandleCommand(Command /* cmd */) override {}

        String GetFreqDisplayText() override;
        String GetClockDisplayText() override;
};

extern AuxPlayerClass AuxPlayer;

#endif
