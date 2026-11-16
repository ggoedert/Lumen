//==============================================================================================================================================================================
/// \file
/// \brief     debug log
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================

#include "lDebugLog.h"
#include "lEngine.h"

/// \cond
#include <deque>
#include <mutex>
/// \endcond

using namespace Lumen;

/// Lumen Hidden namespace
namespace Lumen::Hidden
{
    /// maximum callback log size
    constexpr size_t MaxCallbackLogSize = 256;

    /// state of the log
    struct DebugLogState
    {
        /// guards the state and the calls of the callback, recursive because a callback may log
        std::recursive_mutex mMutex;

        /// log callback
        DebugLog::LogCallback mCallback;

        /// recent log messages waiting for a callback to be set
        std::deque<std::pair<DebugLog::LogLevel, std::string>> mCallbackLog;
    };

    /// get the state of the log, function local so that a message logged during the static initialization of another file finds it constructed
    static DebugLogState &GetDebugLogState()
    {
        static DebugLogState state;
        return state;
    }
}

/// set log callback, null removes it, the messages logged without a callback are kept for the next one
void DebugLog::SetCallback(LogCallback callback)
{
    Hidden::DebugLogState &state = Hidden::GetDebugLogState();
    std::lock_guard lock(state.mMutex);
    state.mCallback = std::move(callback);
    if (!state.mCallback)
    {
        return;
    }

    // sent stored callback log messages to callback
    std::deque<std::pair<DebugLog::LogLevel, std::string>> callbackLog;
    callbackLog.swap(state.mCallbackLog);
    for (auto &[level, message] : callbackLog)
    {
        state.mCallback(level, message);
    }
}

void DebugLog::LogImpl(LogLevel level, std::string_view format, std::format_args args)
{
    std::string_view prefix = "[Log] ";
    switch (level)
    {
    case LogLevel::Error:
        prefix = "[Error] ";
        break;
    case LogLevel::Warning:
        prefix = "[Warning] ";
        break;
    case LogLevel::Info:
        prefix = "[Info] ";
        break;
    case LogLevel::Detail:
        prefix = "[Detail] ";
        break;
    }

    std::string fullMessage(prefix);
    fullMessage += std::vformat(format, args);

    // one message at a time, the log is called from any thread
    Hidden::DebugLogState &state = Hidden::GetDebugLogState();
    std::lock_guard lock(state.mMutex);
    Engine::DebugOutput(fullMessage);

    // either callback log message, or store to callback later
    std::string_view message(fullMessage);
    message.remove_prefix(prefix.size());
    if (state.mCallback)
    {
        state.mCallback(level, message);
    }
    else
    {
        if (state.mCallbackLog.size() >= Hidden::MaxCallbackLogSize)
        {
            state.mCallbackLog.pop_front();
        }
        state.mCallbackLog.emplace_back(level, message);
    }
}
