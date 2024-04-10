/*
 * If not stated otherwise in this file or this component's LICENSE file the
 * following copyright and licenses apply:
 *
 * Copyright 2017-2020 Sky UK
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/*
 * Changes made by Comcast
 * Copyright 2024 Comcast Cable Communications Management, LLC
 * Licensed under the Apache License, Version 2.0
 */

//
//  gatt_audiopipe.h
//

#ifndef GATT_AUDIOPIPE_H
#define GATT_AUDIOPIPE_H

#include "utils/filedescriptor.h"
#include "utils/slot.h"

#include <memory>
#include <gio/gio.h>

// class VoiceCodec;
// class UnixPipeNotifier;


class GattAudioPipe
{
public:
    enum InputCodec {
        IMADVICodec,
        G726Codec
    };

    enum OutputEncoding {
        PCM16,
        ADPCM
    };

public:
    explicit GattAudioPipe(OutputEncoding encoding, int outputPipeFd = -1);
    ~GattAudioPipe();

public:
    bool isValid() const;

    bool isOutputOpen() const;

    bool start();
    void stop();

    int framesReceived() const;
    int framesExpected() const;

    int takeOutputReadFd();

    void addNotification(const uint8_t value[20]);

// signals:
    inline void addOutputPipeClosedSlot(const Slot<> &func)
    {
        m_outputPipeClosedSlots.addSlot(func);
    }
private:
    Slots<> m_outputPipeClosedSlots;

private:
    void onOutputPipeException(int pipeFd);

    void processAudioFrame(const uint8_t frame[100]);

private:
    std::shared_ptr<bool> m_isAlive;
    
    const OutputEncoding m_encoding;

    // VoiceCodec *m_codec;

    int m_outputPipeRdFd;
    int m_outputPipeWrFd;

    // std::shared_ptr<UnixPipeNotifier> m_outputPipeNotifier;

    uint8_t m_frameBuffer[100];
    size_t m_frameBufferOffset;

    int16_t m_decodeBuffer[(96 * 2)];

    bool m_running;

    int m_frameCount;
    GTimer* m_recordingTimer;
    double m_recordingDuration;

    int m_missedSequences;
    uint8_t m_lastSequenceNumber;
};


#endif // !defined(GATT_AUDIOPIPE_H)

