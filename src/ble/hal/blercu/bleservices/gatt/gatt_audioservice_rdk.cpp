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
//  gatt_audioservice.cpp
//

#include "gatt_audioservice_rdk.h"
#include "gatt_audiopipe.h"

#include "blercu/blegattservice.h"
#include "blercu/blegattcharacteristic.h"

#include "ctrlm_log_ble.h"

#include <unistd.h>
#include <errno.h>

// The duration of audio in a single packet is 96 bytes * 2 samples/byte / 16 samples/msec * 1000 usec/msec = 12000 usec
#define AUDIO_PACKET_DURATION_USEC (12000)

using namespace std;

const BleUuid GattAudioServiceRdk::m_serviceUuid(BleUuid::RdkVoice);


GattAudioServiceRdk::GattAudioServiceRdk(GMainLoop* mainLoop)
    : m_isAlive(make_shared<bool>(true))
    , m_packetsPerFrame(5)
    , m_timeoutEventId(-1)
    , m_gainLevel(0xFF)
    , m_audioCodecs(0)
    , m_emitOneTimeStreamingSignal(true)
{
    // clear the last stats
    m_lastStats.lastError = NoError;
    m_lastStats.actualPackets = 0;
    m_lastStats.expectedPackets = 0;

    // setup the state machine
    m_stateMachine.setGMainLoop(mainLoop);
    init();
}

GattAudioServiceRdk::~GattAudioServiceRdk()
{
    *m_isAlive = false;
    // ensure the service is stopped
    stop();
}

// -----------------------------------------------------------------------------
/*!
    Returns the constant gatt service uuid.

 */
BleUuid GattAudioServiceRdk::uuid()
{
    return m_serviceUuid;
}

// -----------------------------------------------------------------------------
/*!
    \internal

    Configures and starts the state machine
 */
void GattAudioServiceRdk::init()
{
    m_stateMachine.setObjectName("GattAudioServiceRdk");

    // add all the states and the super state groupings
    m_stateMachine.addState(IdleState, "Idle");
    m_stateMachine.addState(ReadyState, "Ready");

    m_stateMachine.addState(StreamingSuperState, "StreamingSuperState");
    m_stateMachine.addState(StreamingSuperState, EnableNotificationsState, "EnableNotifications");
    m_stateMachine.addState(StreamingSuperState, StartStreamingState, "StartStreaming");
    m_stateMachine.addState(StreamingSuperState, StreamingState, "Streaming");
    m_stateMachine.addState(StreamingSuperState, StopStreamingState, "StopStreaming");


    // add the transitions:      From State         ->      Event                   ->  To State
    m_stateMachine.addTransition(IdleState,                 StartServiceRequestEvent,   ReadyState);
    m_stateMachine.addTransition(ReadyState,                StopServiceRequestEvent,    IdleState);
    m_stateMachine.addTransition(ReadyState,                StartStreamingRequestEvent, EnableNotificationsState);

    m_stateMachine.addTransition(EnableNotificationsState,  NotificationsEnabledEvent,  StartStreamingState);

    m_stateMachine.addTransition(StartStreamingState,       StreamingStartedEvent,      StreamingState);

    m_stateMachine.addTransition(StreamingState,            StopStreamingRequestEvent,  StopStreamingState);
    m_stateMachine.addTransition(StreamingState,            OutputPipeCloseEvent,       StopStreamingState);

    m_stateMachine.addTransition(StopStreamingState,        StreamingStoppedEvent,      ReadyState);

    m_stateMachine.addTransition(StreamingSuperState,       GattErrorEvent,             ReadyState);

    m_stateMachine.addTransition(StreamingSuperState,       StopServiceRequestEvent,    IdleState);


    // connect to the state entry / exit signals
    m_stateMachine.addEnteredHandler(Slot<int>(m_isAlive, std::bind(&GattAudioServiceRdk::onEnteredState, this, std::placeholders::_1)));
    m_stateMachine.addExitedHandler(Slot<int>(m_isAlive, std::bind(&GattAudioServiceRdk::onExitedState, this, std::placeholders::_1)));


    // set the initial state of the state machine and start it
    m_stateMachine.setInitialState(IdleState);
    m_stateMachine.start();
}

// -----------------------------------------------------------------------------
/*!
    \internal

    Attempts to create a proxy to the GATT interface for the Audio Codecs
    characteristic, returns \c true on success and \c false on failure.

 */
bool GattAudioServiceRdk::getAudioCodecsCharacteristic(const shared_ptr<const BleGattService> &gattService)
{
    // don't re-create if we already have valid proxies
    if (m_audioCodecsCharacteristic && m_audioCodecsCharacteristic->isValid()) {
        return true;
    }

    // get the chararacteristic for the audio control
    m_audioCodecsCharacteristic = gattService->characteristic(BleUuid::AudioCodecs);
    if (!m_audioCodecsCharacteristic || !m_audioCodecsCharacteristic->isValid()) {
        XLOGD_WARN("failed to get audio codecs characteristic");
        return false;
    }

    // set the timeout to two slave latencies, rather than the full 30 seconds
    m_audioCodecsCharacteristic->setTimeout(11000);

    return true;
}

// -----------------------------------------------------------------------------
/*!
    \internal

    Attempts to create a proxy to the GATT interface for the Audio Gain
    characteristic, returns \c true on success and \c false on failure.

 */
bool GattAudioServiceRdk::getAudioGainCharacteristic(const shared_ptr<const BleGattService> &gattService)
{
    // don't re-create if we already have valid proxies
    if (m_audioGainCharacteristic && m_audioGainCharacteristic->isValid()) {
        return true;
    }

    // get the chararacteristic for the audio control
    m_audioGainCharacteristic = gattService->characteristic(BleUuid::AudioGain);
    if (!m_audioGainCharacteristic || !m_audioGainCharacteristic->isValid()) {
        XLOGD_WARN("failed to get audio gain characteristic");
        return false;
    }

    // set the timeout to two slave latencies, rather than the full 30 seconds
    m_audioGainCharacteristic->setTimeout(11000);

    return true;
}

// -----------------------------------------------------------------------------
/*!
    \internal

    Attempts to create a proxy to the GATT interface for the Audio Control
    characteristic, returns \c true on success and \c false on failure.

 */
bool GattAudioServiceRdk::getAudioControlCharacteristic(const shared_ptr<const BleGattService> &gattService)
{
    // don't re-create if we already have valid proxies
    if (m_audioCtrlCharacteristic && m_audioCtrlCharacteristic->isValid()){
        return true;
    }

    // get the chararacteristic for the audio control
    m_audioCtrlCharacteristic = gattService->characteristic(BleUuid::AudioControl);
    if (!m_audioCtrlCharacteristic || !m_audioCtrlCharacteristic->isValid()) {
        XLOGD_WARN("failed to get audio control characteristic");
        return false;
    }

    return true;
}

// -----------------------------------------------------------------------------
/*!
    \internal

    Attempts to create a proxy to the GATT interface for the Audio Data
    characteristic, returns \c true on success and \c false on failure.

 */
bool GattAudioServiceRdk::getAudioDataCharacteristic(const shared_ptr<const BleGattService> &gattService)
{
    // don't re-create if we already have valid proxies
    if (m_audioDataCharacteristic && m_audioDataCharacteristic->isValid()){
        return true;
    }

    // get the chararacteristic for the audio data
    m_audioDataCharacteristic = gattService->characteristic(BleUuid::AudioData);
    if (!m_audioDataCharacteristic || !m_audioDataCharacteristic->isValid()) {
        XLOGD_WARN("failed to get audio data characteristic");
        return false;
    }

    return true;
}

// -----------------------------------------------------------------------------
/*!
    Starts the service by sending a initial request for the audio to stop
    streaming.  When a reply is received we signal that this service is now
    ready.
 */
bool GattAudioServiceRdk::start(const shared_ptr<const BleGattService> &gattService)
{
    // sanity check the supplied info is valid
    if (!gattService->isValid() || (gattService->uuid() != m_serviceUuid)) {
        XLOGD_WARN("invalid voice gatt service info");
        return false;
    }

    // get the dbus proxies to the audio characteristics
    if (!getAudioGainCharacteristic(gattService) ||
        !getAudioControlCharacteristic(gattService) ||
        !getAudioDataCharacteristic(gattService) ||
        !getAudioCodecsCharacteristic(gattService)) {
        XLOGD_WARN("failed to get one or more gatt characteristics");
        return false;
    }

    requestGainLevel();
    requestAudioCodecs();

    // check we're not already started
    if (m_stateMachine.state() != IdleState) {
        XLOGD_WARN("service already started");
        return true;
    }

    m_stateMachine.postEvent(StartServiceRequestEvent);
    return true;
}

// -----------------------------------------------------------------------------
/*!
    Stops the service

 */
void GattAudioServiceRdk::stop()
{
    // if currently streaming then set the last error as 'disconnected'
    if (m_stateMachine.inState(StreamingSuperState)) {
        m_lastStats.lastError = DeviceDisconnectedError;
    }

    // post the event to move the state machine
    m_stateMachine.postEvent(StopServiceRequestEvent);
}

// -----------------------------------------------------------------------------
/*!
    \reimp

 */
bool GattAudioServiceRdk::isReady() const
{
    return m_stateMachine.inState( { ReadyState, StreamingSuperState } );
}

// -----------------------------------------------------------------------------
/*!
    \reimp

 */
bool GattAudioServiceRdk::isStreaming() const
{
    return m_stateMachine.inState(StreamingState);
}

// -----------------------------------------------------------------------------
/*!
    \internal

 */
void GattAudioServiceRdk::onEnteredState(int state)
{
    switch (state) {
        case IdleState:
            if (m_audioDataCharacteristic) {
                XLOGD_INFO("Disabling notifications for m_audioDataCharacteristic");
                m_audioDataCharacteristic->disableNotifications();
            }
            m_audioGainCharacteristic.reset();
            m_audioCtrlCharacteristic.reset();
            m_audioDataCharacteristic.reset();
            break;

        case ReadyState:
            m_readySlots.invoke();
            break;

        case EnableNotificationsState:
            onEnteredEnableNotificationsState();
            break;

        case StartStreamingState:
            onEnteredStartStreamingState();
            break;
        case StreamingState:
            onEnteredStreamingState();
            break;
        case StopStreamingState:
            onEnteredStopStreamingState();
            break;

        default:
            // don't care about other states
            break;
    }
}

// -----------------------------------------------------------------------------
/*!
    \internal

 */
void GattAudioServiceRdk::onExitedState(int state)
{
    switch (state) {
        case StreamingState:
            onExitedStreamingState();
            break;
            
        case StreamingSuperState:
            onExitedStreamingSuperState();
            break;

        default:
            // don't care about other states
            break;
    }
}

// -----------------------------------------------------------------------------
/*!
    \internal

    Private slot called upon entry to the 'enable notifications' state, this is
    where we ask the system to set the CCCD and start funneling notifications to
    the app.

 */
void GattAudioServiceRdk::onEnteredEnableNotificationsState()
{
    auto replyHandler = [this](PendingReply<> *reply)
        {
            if (reply->isError()) {
                // this is bad if this happens as we won't get updates, so we install a timer to 
                // retry enabling notifications in a couple of seconds time
                XLOGD_ERROR("failed to enable audio notifications due to <%s>", 
                        reply->errorMessage().c_str());

                m_lastStats.lastError = StreamingError::InternalError;
                m_stateMachine.postEvent(GattErrorEvent);

            } else {
                // notifications enabled so post an event to the state machine
                m_stateMachine.postEvent(NotificationsEnabledEvent);
            }
        };

    if (m_audioDataCharacteristic->notificationsEnabled()) {
        
        // notifications already enabled so post an event to the state machine
        m_stateMachine.postEvent(NotificationsEnabledEvent);

    } else {
        m_audioDataCharacteristic->enableNotifications(
                Slot<const std::vector<uint8_t> &>(m_isAlive,
                    std::bind(&GattAudioServiceRdk::onAudioDataNotification, this, std::placeholders::_1)), 
                PendingReply<>(m_isAlive, replyHandler));
    }
}

// -----------------------------------------------------------------------------
/*!
    \internal

    Called on entry to the start streaming state, here we need to perform the
    GATT write to enable the audio streaming on the RCU.

 */
void GattAudioServiceRdk::onEnteredStartStreamingState()
{
    // lambda invoked when the request returns
    auto replyHandler = [this](PendingReply<> *reply)
        {
            if (reply->isError()) {
                XLOGD_ERROR("failed to write audio control characteristic due to <%s>", 
                        reply->errorMessage().c_str());

                m_lastStats.lastError = StreamingError::InternalError;
                m_stateMachine.postEvent(GattErrorEvent);

            } else {
                m_stateMachine.postEvent(StreamingStartedEvent);
            }
        };


    // the first byte is the codec to use, the second byte is to enable voice
    const vector<uint8_t> value({ 0x01, 0x01 });

    // send a write request to write the control characteristic
    m_audioCtrlCharacteristic->writeValueWithoutResponse(value, PendingReply<>(m_isAlive, replyHandler));
}

// -----------------------------------------------------------------------------
/*!
    \internal

    Called on entry to the streaming state, here we just tell the audio pipe to
    start streaming and complete the promise.

 */
void GattAudioServiceRdk::onEnteredStreamingState()
{
    std::unique_lock<std::mutex> guard(mAudioPipeMutex);

    // sanity check we have an audio output pipe
    if (!m_audioPipe) {
        XLOGD_ERROR("odd, no audio pipe already created");
        m_lastStats.lastError = StreamingError::InternalError;
        m_stateMachine.postEvent(GattErrorEvent);
        return;
    }

    if (!m_audioPipe->isOutputOpen()) {
        XLOGD_ERROR("output pipe closed before streaming started");
    }


    // connect to the closed signal from the client audio pipe
    m_audioPipe->addOutputPipeClosedSlot(Slot<>(m_isAlive, 
            std::bind(&GattAudioServiceRdk::onOutputPipeClosed, this)));


    // and finally start the audio pipe
    m_audioPipe->start();



    // complete the pending operation with a positive result
    if (m_startStreamingPromise) {
        XLOGD_DEBUG("about to call m_audioPipe->takeOutputReadFd");

        int fd = m_audioPipe->takeOutputReadFd();
        XLOGD_DEBUG("returned from m_audioPipe->takeOutputReadFd, fd = %d", fd);

        m_startStreamingPromise->setResult(fd);
        m_startStreamingPromise->finish();
        m_startStreamingPromise.reset();
    } else {
        XLOGD_ERROR("odd, missing promise to send the reply to");
    }

    // schedule a timeout event for automatically cancelling the voice search after 30 seconds
    m_timeoutEventId = m_stateMachine.postDelayedEvent(StopStreamingRequestEvent, 30000);

    // Once streaming data is actually received, emit the streamingChanged signal a single time
    m_emitOneTimeStreamingSignal = true;
}

// -----------------------------------------------------------------------------
/*!
    \internal

    Called on exit from the streaming state, here we just tell the audio pipe to
    stop streaming.

 */
void GattAudioServiceRdk::onExitedStreamingState()
{
    std::unique_lock<std::mutex> guard(mAudioPipeMutex);

    // destroy the audio pipe
    if (!m_audioPipe) {
        XLOGD_ERROR("odd, audio pipe not created ?");
    } else {

        // before destruction get the frame stats
        m_audioPipe->stop();
        m_lastStats.actualPackets = m_audioPipe->framesReceived() * m_packetsPerFrame;
        m_lastStats.expectedPackets = m_audioPipe->framesExpected(m_missedSequences, AUDIO_PACKET_DURATION_USEC) * m_packetsPerFrame;
        m_lastStats.expectedPackets = std::max(m_lastStats.expectedPackets, m_lastStats.actualPackets);

        XLOGD_INFO("audio frame stats: actual=%u, expected=%u",
              m_lastStats.actualPackets, m_lastStats.expectedPackets);

        // destroy the audio pipe (closes all file handles)
        m_audioPipe.reset();
    }
    guard.unlock();

    // cancel the timeout event
    if (m_timeoutEventId >= 0) {
        m_stateMachine.cancelDelayedEvent(m_timeoutEventId);
        m_timeoutEventId = -1;
    }

    // tell anyone who cares that streaming has stopped, but only if we've received actual
    // audio data and streamingChanged(true) was previously signaled
    if (!m_emitOneTimeStreamingSignal) {
        m_streamingChangedSlots.invoke(false);
    }
}

// -----------------------------------------------------------------------------
/*!
    \internal

    Private slot called when the user requests to stop streaming or the output
    pipe has been closed and therefore we've entered the 'stop streaming' state.
    In this state we just send a request to the RCU to stop streaming.

 */
void GattAudioServiceRdk::onEnteredStopStreamingState()
{

    // lambda invoked when the request returns
    auto replyHandler = [this](PendingReply<> *reply)
        {
            // check for errors
            if (reply->isError()) {
                XLOGD_ERROR("failed to write audio control characteristic due to <%s>", 
                        reply->errorMessage().c_str());

                m_lastStats.lastError = StreamingError::InternalError;
                m_stateMachine.postEvent(GattErrorEvent);

            } else {
                m_stateMachine.postEvent(StreamingStoppedEvent);
            }
        };


    // the first byte is the codec to use, the second byte is to enable voice
    const vector<uint8_t> value({ 0x01, 0x00 });

    // send a write request to write the control characteristic
    m_audioCtrlCharacteristic->writeValueWithoutResponse(value, PendingReply<>(m_isAlive, replyHandler));
}

// -----------------------------------------------------------------------------
/*!
    \internal

    Private slot called when the state machine leaves the 'streaming super'
    state. In this state we destroy the output fifo as the streaming has stopped.
 */
void GattAudioServiceRdk::onExitedStreamingSuperState()
{
    std::unique_lock<std::mutex> guard(mAudioPipeMutex);

    // close the streaming pipe (if we haven't already)
    if (m_audioPipe) {
        m_lastStats.actualPackets = m_audioPipe->framesReceived() * m_packetsPerFrame;
        m_lastStats.expectedPackets = m_audioPipe->framesExpected(m_missedSequences, AUDIO_PACKET_DURATION_USEC) * m_packetsPerFrame;
        m_lastStats.expectedPackets = std::max(m_lastStats.expectedPackets, m_lastStats.actualPackets);

        m_audioPipe.reset();

        XLOGD_INFO("audio frame stats: actual=%u, expected=%u",
              m_lastStats.actualPackets, m_lastStats.expectedPackets);
    }
    guard.unlock();

    // complete any promises that may still be outstanding
    if (m_stopStreamingPromise) {
        m_stopStreamingPromise->finish();
        m_stopStreamingPromise.reset();
    }

    if (m_startStreamingPromise) {
        m_startStreamingPromise->setError("Streaming stopped");
        m_startStreamingPromise->finish();
        m_startStreamingPromise.reset();
    }
}

// -----------------------------------------------------------------------------
/*!
    \internal

    Called when a notification is received from the Audio Data characteristic.

 */
void GattAudioServiceRdk::onAudioDataNotification(const vector<uint8_t> &value)
{
    // This way the streamingChanged signal is emitted only when we actually receive
    // audio data.  But this should only be emitted for the first notification.
    if (m_emitOneTimeStreamingSignal) {
        m_streamingChangedSlots.invoke(true);
        m_emitOneTimeStreamingSignal = false;
    }

    // all notifications from the audio pipe should be 20 bytes in size, any
    // other size is an error
    if (value.size() != 20) {
        XLOGD_WARN("audio data notification not 20 bytes in size (%d bytes)", value.size());
        return;
    }

    std::unique_lock<std::mutex> guard(mAudioPipeMutex);
    // add the notification to the audio pipe
    if (m_audioPipe) {
        m_audioPipe->addNotification(reinterpret_cast<const uint8_t*>(value.data()), value.size());
    }
}

// -----------------------------------------------------------------------------
/*!
    \internal

    Called when AS has closed the voice audio pipe, it does this when it wants
    to stop the audio streaming.

 */
void GattAudioServiceRdk::onOutputPipeClosed()
{
    XLOGD_INFO("audio output pipe closed");

    m_stateMachine.postEvent(OutputPipeCloseEvent);
}

// -----------------------------------------------------------------------------
/*!
    \overload

    The gain level is currently not used in a real production box, however
    just in case for debugging we get the gain level as a blocking operation.

    \note This may block for the slave latency period, which is 5 seconds.

 */
uint8_t GattAudioServiceRdk::gainLevel() const
{
    return m_gainLevel;
}

// -----------------------------------------------------------------------------
/*!
    \overload
    Audio Codecs bit mask listing the codecs supported by the remote
 */
uint32_t GattAudioServiceRdk::audioCodecs() const
{
    return m_audioCodecs;
}

// -----------------------------------------------------------------------------
/*!
    \overload
    Audio format used by the remote for the specified encoding
 */
bool GattAudioServiceRdk::audioFormat(Encoding encoding, AudioFormat &format) const
{
    if(encoding == Encoding::ADPCM_FRAME) {
        format.setFrameInfo(100, 4);
        format.setHeaderInfoAdpcm(1, 2, 3, 0, 0, 0xFF);
        return(true);
    } else if(encoding == Encoding::PCM16) {
        format.setFrameInfo(100, 0);
        return(true);
    }
    XLOGD_ERROR("Invalid encoding type");
    return(false);
}

// -----------------------------------------------------------------------------
/*!
    \internal

    Sends a request to org.bluez.GattCharacteristic1.Value() to get the value
    propery of the characteristic which contains the current gain level.

 */
void GattAudioServiceRdk::requestGainLevel()
{
    // lambda invoked when the request returns
    auto replyHandler = [this](PendingReply<std::vector<uint8_t>> *reply)
        {
            if (reply->isError()) {
                XLOGD_ERROR("failed to get gain level due to <%s>", reply->errorMessage().c_str());
            } else {
                std::vector<uint8_t> value;
                value = reply->result();
                
                if (value.size() == 1) {
                    m_gainLevel = value[0];
                    XLOGD_INFO("Successfully read from RCU gain level = %u", m_gainLevel);
                    m_gainLevelChangedSlots.invoke(m_gainLevel);
                } else {
                    XLOGD_ERROR("gain value received has invalid length (%d bytes)", value.size());
                }
            }
        };


    // send a request to the bluez daemon to read the characteristic
    m_audioGainCharacteristic->readValue(PendingReply<std::vector<uint8_t>>(m_isAlive, replyHandler));
}

// -----------------------------------------------------------------------------
/*!
    \internal

    Sends a request to org.bluez.GattCharacteristic1.Value() to get the value
    propery of the characteristic which contains the current audio codec.

 */
void GattAudioServiceRdk::requestAudioCodecs()
{
    // lambda invoked when the request returns
    auto replyHandler = [this](PendingReply<std::vector<uint8_t>> *reply)
        {
            if (reply->isError()) {
                XLOGD_ERROR("failed to get audio codec due to <%s>", reply->errorMessage().c_str());
            } else {
                std::vector<uint8_t> value;
                value = reply->result();
                
                if (value.size() == sizeof(m_audioCodecs)) {
                    memcpy(&m_audioCodecs, value.data(), sizeof(m_audioCodecs));
                    XLOGD_INFO("Successfully read from RCU audio codecs bit mask = 0x%X", m_audioCodecs);
                    m_audioCodecsChangedSlots.invoke(m_audioCodecs);
                } else {
                    XLOGD_ERROR("audio codec received has invalid length (%d bytes)", value.size());
                }
            }
        };


    // send a request to the bluez daemon to read the characteristic
    m_audioCodecsCharacteristic->readValue(PendingReply<std::vector<uint8_t>>(m_isAlive, replyHandler));
}

// -----------------------------------------------------------------------------
/*!
    \overload

    The gain level is currently not used in a real production box, however
    just in case for debugging we get the gain level as a blocking operation.

    \note This may block for the slave latency period, which is 5 seconds.

 */
void GattAudioServiceRdk::setGainLevel(uint8_t level)
{
    // check if the service is running, if not give up
    if (!m_audioGainCharacteristic || m_stateMachine.inState(IdleState)) {
        return;
    }


    // lambda invoked when the request returns
    auto replyHandler = [this](PendingReply<> *reply)
        {
            // check for errors (only for logging)
            if (reply->isError()) {
                XLOGD_ERROR("failed to write audio gain level due to <%s>", reply->errorMessage().c_str());
            } else {
                XLOGD_INFO("successfully wrote audio gain level, reading new value");
                requestGainLevel();
            }
        };


    // send a request to the bluez daemon to read the characteristic
    const vector<uint8_t> value(1, level);
    XLOGD_INFO("sending gain level = %u", level);
    m_audioGainCharacteristic->writeValue(value, PendingReply<>(m_isAlive, replyHandler));
}


// -----------------------------------------------------------------------------
/*!
    \overload

 */
void GattAudioServiceRdk::startStreaming(Encoding encoding, PendingReply<int> &&reply)
{
    // check the current state
    if (m_stateMachine.state() != ReadyState) {
        reply.setError("Service is not ready");
        reply.finish();
        return;
    }

    // check we don't already have an outstanding pending call
    if (m_startStreamingPromise || m_stopStreamingPromise) {
        reply.setError("Service is busy");
        reply.finish();
        return;
    }

    // clear the last stats
    m_lastStats.lastError = NoError;
    m_lastStats.actualPackets = 0;
    m_lastStats.expectedPackets = 0;
    m_missedSequences = 0;
    m_lastSequenceNumber = 0;

    GattAudioPipe::cbFrameValidator frameValidator = std::bind(&GattAudioServiceRdk::validateFrame, this, std::placeholders::_1, std::placeholders::_2);

    std::unique_lock<std::mutex> guard(mAudioPipeMutex);

    // create a new audio pipe for the client
    m_audioPipe = make_shared<GattAudioPipe>(100, frameValidator);
    if (!m_audioPipe || !m_audioPipe->isValid()) {
        m_audioPipe.reset();
        guard.unlock();
        m_lastStats.lastError = StreamingError::InternalError;
        reply.setError("Failed to create streaming pipe");
        reply.finish();
        return;
    }


    // create a promise to store the result of the streaming
    m_startStreamingPromise = make_shared<PendingReply<int>>(std::move(reply));


    // post a message to the state machine to start moving into the streaming state
    m_stateMachine.postEvent(StartStreamingRequestEvent);
}

// -----------------------------------------------------------------------------
/*!
    \overload

 */
void GattAudioServiceRdk::stopStreaming(PendingReply<> &&reply)
{
    // check the service is ready
    if (m_stateMachine.state() != StreamingState) {
        reply.setError("Service not currently streaming");
        reply.finish();
        return;
    }

    // check we don't already have an outstanding pending call
    if (m_startStreamingPromise || m_stopStreamingPromise) {
        reply.setError("Service is busy");
        reply.finish();
        return;
    }


    // create a promise to store the result of the streaming
    m_stopStreamingPromise = make_shared<PendingReply<>>(std::move(reply));

    // post a message to the state machine
    m_stateMachine.postEvent(StopStreamingRequestEvent);
}

// -----------------------------------------------------------------------------
/*!
    \overload
 
    Examines the header of each frame to check for errors.

 */
void GattAudioServiceRdk::validateFrame(const uint8_t *frame, uint32_t frameCount) {
    const uint8_t sequenceNumber = frame[0];
    const uint8_t stepIndex = frame[1];
    const int16_t prevValue = (int16_t(frame[2]) << 0) | (int16_t(frame[3]) << 8);

    XLOGD_DEBUG("frame: [%3hhu] <%3hhu,0x%04x> %02x %02x %02x ...", sequenceNumber, stepIndex, uint16_t(prevValue), frame[4], frame[5], frame[6]);

    if (frameCount != 0) {
        // not the first frame so check the sequence number, this gives us how
        // many frames where lost, however the catch is the sequence number is
        // only 8-bits so it could wrap all the way around if we dropped 255
        // frames (~ 3 seconds of data)
        const uint8_t expectedSeqNumber = m_lastSequenceNumber + 1;
        if (expectedSeqNumber != sequenceNumber) {
            uint8_t missed = sequenceNumber - expectedSeqNumber;
            m_missedSequences += missed;
        }
    }

    // store the last sequence number
    m_lastSequenceNumber = sequenceNumber;
}

// -----------------------------------------------------------------------------
/*!
    \overload
 
    Returns the status of the current or previous audio recording.  Because this
    API can return to previous state, this object must store the last error
    state even across the service starting / stopping.

 */
void GattAudioServiceRdk::status(uint32_t &lastError, uint32_t &expectedPackets, uint32_t &actualPackets)
{
    std::unique_lock<std::mutex> guard(mAudioPipeMutex);

    // if the audio pipe is still alive then use the latest stats from that
    if (m_audioPipe) {
        lastError = NoError;
        actualPackets = m_audioPipe->framesReceived() * m_packetsPerFrame;
        expectedPackets = m_audioPipe->framesExpected(m_missedSequences, AUDIO_PACKET_DURATION_USEC) * m_packetsPerFrame;
        expectedPackets = std::max(expectedPackets, actualPackets);

    } else {
        // otherwise use the stored stats
        lastError = m_lastStats.lastError;
        actualPackets = m_lastStats.actualPackets;
        expectedPackets = m_lastStats.expectedPackets;
    }
}

