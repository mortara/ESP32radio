#include <Arduino.h>
#include <cbuf.h>

#ifndef BLUETOOTSINK_H
#define BLUETOOTSINK_H

char bluetooth_media_title[255];
bool f_bluetoothsink_metadata_received = false;

cbuf circBuffer(1024 * 24);



void avrc_metadata_callback(uint8_t data1, const uint8_t *data2) {
    Serial.printf("AVRC metadata rsp: attribute id 0x%x, %s\n", data1, data2);
    if (data1 == 0x1) { // Title
        strncpy(bluetooth_media_title, (char *)data2, sizeof(bluetooth_media_title) - 1);
    } else if (data1 == 0x2) {
        strncat(bluetooth_media_title, " - ", sizeof(bluetooth_media_title) - 1);
        strncat(bluetooth_media_title, (char *)data2, sizeof(bluetooth_media_title) - 1);
        f_bluetoothsink_metadata_received = true;
    }
}

void read_data_stream(const uint8_t *data, uint32_t length) {
  
  if (circBuffer.room() > length) { // If we get -1 here it means nothing could be read from the stream
    if (length > 0) { // Add them to the circular buffer
      circBuffer.write((char *)data, length); // length seems to be 4096 every time
      //Serial.printf("\nRead %lu bytes", length);
    }
  } else {
    //Serial.println("\nNothing to read from the stream");
  }  
}


unsigned char bt_wav_header[44] = {
    0x52, 0x49, 0x46, 0x46, // RIFF
    0xFF, 0xFF, 0xFF, 0xFF, // size
    0x57, 0x41, 0x56, 0x45, // WAVE
    0x66, 0x6d, 0x74, 0x20, // fmt
    0x10, 0x00, 0x00, 0x00, // subchunk1size
    0x01, 0x00,             // audio format - pcm
    0x02, 0x00,             // numof channels
    0x44, 0xac, 0x00, 0x00, //, samplerate 44k1: 0x44, 0xac, 0x00, 0x00       48k: 48000: 0x80, 0xbb, 0x00, 0x00,
    0x10, 0xb1, 0x02, 0x00, //byterate
    0x04, 0x00,             // blockalign
    0x10, 0x00,             // bits per sample - 16
    0x64, 0x61, 0x74, 0x61, // subchunk3id -"data"
    0xFF, 0xFF, 0xFF, 0xFF  // subchunk3size (endless)
};



#endif
