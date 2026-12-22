#include <Arduino.h>
#include <SI4735.h>

#ifndef SI4735CHIP_H
#define SI4735CHIP_H

// The library keeps some of its state to itself. This opens up what the tuner
// needs of it.
class Si4735Chip : public SI4735
{
    public:
        // setAM() only powers the chip up when the last mode was not AM. After
        // a powerDown() the mode has to be forgotten, or AM stays switched off.
        void ForgetMode() { lastMode = 0xFF; }

        // The library keeps the RDS station name across a frequency change
        void ForgetStationName() { clearRdsBuffer0A(); }

        // The name arrives in four parts of two characters. True once all of
        // them have been received since ForgetStationName().
        bool StationNameComplete() const
        {
            return memchr(rds_buffer0A, 0, 8) == nullptr;
        }

        // Frequency of the last getStatus(). Unlike getFrequency() this does
        // not cancel a running station search.
        uint16_t StatusFrequency()
        {
            currentWorkFrequency = joinBytes(currentStatus.resp.READFREQH, currentStatus.resp.READFREQL);
            return currentWorkFrequency;
        }

        // Raw blocks of the RDS group read by the last getRdsStatus()
        uint16_t RdsBlockA() const { return joinBytes(currentRdsStatus.resp.BLOCKAH, currentRdsStatus.resp.BLOCKAL); }
        uint16_t RdsBlockB() const { return joinBytes(currentRdsStatus.resp.BLOCKBH, currentRdsStatus.resp.BLOCKBL); }
        uint16_t RdsBlockC() const { return joinBytes(currentRdsStatus.resp.BLOCKCH, currentRdsStatus.resp.BLOCKCL); }
        uint16_t RdsBlockD() const { return joinBytes(currentRdsStatus.resp.BLOCKDH, currentRdsStatus.resp.BLOCKDL); }

    private:
        static uint16_t joinBytes(uint8_t high, uint8_t low) { return (uint16_t)((high << 8) | low); }
};

#endif
