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
//  statemachine.h
//

#ifndef STATEMACHINE_H
#define STATEMACHINE_H

#include <functional>
#include <queue>
#include <map>
#include <string>
#include <unordered_set>
#include <vector>
#include <mutex>

namespace Event {
    typedef enum {
        None = 0,
        StateMachineWrapped,
        User = 1000,
        MaxUser = 65535
    } Type;
};

class StateMachine
{
public:
    StateMachine();
    virtual ~StateMachine();

protected:
    // void customEvent(QEvent *event) override;
    // gboolean timerEvent(gpointer user_data);

public:
    bool addState(int state, const std::string &name = std::string());
    bool addState(int parentState, int state, const std::string &name = std::string());

    bool addTransition(int fromState, Event::Type eventType, int toState);
//     bool addTransition(int fromState, const QObject *sender, const char *signal,
//                        int toState);
// #ifdef Q_QDOC
//     bool addTransition(int fromState, const QObject *sender,
//                        PointerToMemberFunction signal, int toState);
// #else
//     template <typename Func>
//     inline bool addTransition(int fromState,
//                               const typename QtPrivate::FunctionPointer<Func>::Object *obj, Func signal,
//                               int toState)
//     {
//         int64_t id = m_signalIdCounter++;

//         std::function<void()> functor =
//             std::bind(&StateMachine::onSignalTransition, this, id);

//         QMetaObject::Connection c =
//             QObject::connect(obj, signal, this, functor, Qt::AutoConnection);
//         if (c && !setSignalTransition(fromState, toState, id)) {
//             QObject::disconnect(c);
//             return false;
//         }

//         return c;
//     }
// #endif // Q_QDOC

    bool setInitialState(int state);
    bool setInitialState(int parentState, int state);

    bool setFinalState(int state);
    bool setFinalState(int parentState, int state);

    void postEvent(Event::Type eventType);
    int64_t postDelayedEvent(Event::Type eventType, int delay);
    bool cancelDelayedEvent(int64_t id);
    bool cancelDelayedEvents(Event::Type eventType);

    int state() const;
    bool inState(int state) const;
    bool inState(const std::unordered_set<int> &states) const;

    std::string stateName(int state = -1) const;

    bool isRunning() const;
    void setObjectName(std::string name);
    std::string getObjectName();

    // QtMsgType transistionLogLevel() const;
    // const QLoggingCategory* transistionLogCategory() const;
    // void setTransistionLogLevel(QtMsgType type, const QLoggingCategory *category = nullptr);
    
    bool start();
    void stop();

public:
    static const Event::Type FinishedEvent = Event::StateMachineWrapped;


public:
    std::function<void()> m_finished;
    std::function<void(int)> m_entered;
    std::function<void(int)> m_exited;
    std::function<void(int, int)> m_transition;

    void addFinishedHandler(std::function<void()> func)
    {
        m_finished = std::move(func);
    }
    void addEnteredHandler(std::function<void(int)> func)
    {
        m_entered = std::move(func);
    }
    void addExitedHandler(std::function<void(int)> func)
    {
        m_exited = std::move(func);
    }
    void addTransitionHandler(std::function<void(int, int)> func)
    {
        m_transition = std::move(func);
    }

    int shouldMoveState(Event::Type eventType) const;
    void triggerStateMove(int newState);
    
private:
    // bool setSignalTransition(int fromState, int toState, int64_t signalId);
    // void onSignalTransition(int64_t signalId);

    void moveToState(int newState);

    std::vector<int> stateTreeFor(int state, bool bottomUp) const;

    void cleanUpEvents();

    void logTransition(int oldState, int newState) const;

private:
    // QtMsgType m_transitionLogLevel;
    // QLoggingCategory const *m_transitionLogCategory;

private:
    struct Transition {
        int targetState;
        enum { EventTransition, SignalTransition } type;
        Event::Type eventType;
        // union {
        //  Event::Type eventType;
        //  int64_t signalId;
        // };
    };

    struct State {
        int parentState;
        int initialState;
        bool hasChildren;
        bool isFinal;
        std::string name;
        std::vector<Transition> transitions;
    };

    std::map<int, State> m_states;

    int m_currentState;
    int m_initialState;
    int m_finalState;

    bool m_running;
    std::string m_objectName;

    // QAtomicInteger<int64_t> m_signalIdCounter;
    // static bool is_running(std::atomic_bool &abool) { return (abool.load() == true) ? true : false; }
    // static void turn_on(std::atomic_bool &abool) { abool.store(true); }
    // static void turn_off(std::atomic_bool &abool) { abool.store(false); }

    bool m_stopPending;
    bool m_withinStateMover;
    std::queue<Event::Type> m_localEvents;

    uint64_t m_delayedEventIdCounter;

public:
    struct DelayedEvent {
        unsigned int timerId;
        Event::Type eventType;
    };
    std::mutex m_delayedEventsLock;
    std::map<int64_t, DelayedEvent> m_delayedEvents;
};


#endif // !defined(STATEMACHINE_H)
