//==============================================================================================================================================================================
/// \file
/// \brief     Editor Log
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#ifdef EDITOR

#include "lEditorLog.h"
#include "lImGuiLib.h"

/// \cond
#include <deque>
#include <fstream>
#include <mutex>
/// \endcond

using namespace Lumen;

/// EditorLog::Impl class
class EditorLog::Impl
{
    CLASS_NO_DEFAULT_CTOR(Impl);
    CLASS_NO_COPY_MOVE(Impl);
    CLASS_PTR_UNIQUEMAKER(Impl);

public:
    /// constructs editor
    explicit Impl(const std::string &logFilename) : mLogFile(logFilename, std::ios::out | std::ios::trunc), mWindowOpen(true), mAutoScroll(true), mCurrentLogLevel(1) {}

    /// destructor
    ~Impl()
    {
        if (mLogFile.is_open())
        {
            mLogFile.close();
        }
    }

    /// editor log dialog name
    static const char *Name()
    {
        return sName;
    }

    /// run editor log
    void Run()
    {
        // a message can be added from another thread while the log is drawn
        std::lock_guard lock(mMutex);

        if (mWindowOpen)
        {
            if (!ImGui::Begin(sName, &mWindowOpen, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoFocusOnAppearing))
            {
                ImGui::End();
                return;
            }

            // options menu
            if (ImGui::BeginPopup("Options"))
            {
                ImGui::Checkbox("Auto-scroll", &mAutoScroll);
                ImGui::EndPopup();
            }

            // combo box to switch log level
            const char *logLevelArray[] = { "Detail", "Info", "Warning", "Error" };

            // calc the width required by the combo box
            float maxWidth = 0;
            for (int i = 0; i < IM_ARRAYSIZE(logLevelArray); i++)
            {
                float width = ImGui::CalcTextSize(logLevelArray[i]).x;
                if (width > maxWidth) maxWidth = width;
            }
            float totalWidth = maxWidth + ImGui::GetStyle().FramePadding.x * 2.0f + ImGui::GetFrameHeight();

            // draw the combo box
            ImGui::SetNextItemWidth(totalWidth);
            int logLevel = mCurrentLogLevel;
            if (ImGui::Combo("##LogLevel", &logLevel, logLevelArray, IM_ARRAYSIZE(logLevelArray))) {}
            ImGui::SameLine();

            // main window
            if (ImGui::Button("Options"))
            {
                ImGui::OpenPopup("Options");
            }
            ImGui::SameLine();
            bool clear = ImGui::Button("Clear");
            ImGui::SameLine();
            bool copy = ImGui::Button("Copy");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(-1);
            static char inputFilter[256] = "";
            ImGui::InputTextWithHint("##filter", "Filter...", inputFilter, sizeof(inputFilter));

            ImGui::Separator();

            if (ImGui::BeginChild("scrolling", ImVec2(0, 0), ImGuiChildFlags_None, ImGuiWindowFlags_HorizontalScrollbar))
            {
                bool wasAtBottom = ImGui::GetScrollY() >= ImGui::GetScrollMaxY();

                if (clear)
                {
                    Clear();
                }
                if (copy)
                {
                    ImGui::LogToClipboard();
                }

                ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8, 0));

                std::deque<AppLogMessage> *appLog = &mAppLog;
                bool filterChanged = SetFilter(logLevel, inputFilter);
                if (!mCurrentFilter.empty() || mCurrentLogLevel > 0)
                {
                    appLog = &mFilteredAppLog;
                }

                ImGuiListClipper clipper;
                clipper.Begin(static_cast<int>(appLog->size()));
                while (clipper.Step())
                {
                    for (int line_no = clipper.DisplayStart; line_no < clipper.DisplayEnd; line_no++)
                    {
                        PrintLog((*appLog)[line_no]);
                    }
                }
                clipper.End();

                ImGui::PopStyleVar();

                if (filterChanged || (mAutoScroll && wasAtBottom))
                    ImGui::SetScrollHereY(1.0f);
            }
            ImGui::EndChild();

            ImGui::End();
        }
    }

    /// add message to editor log
    void AddMessage(DebugLog::LogLevel level, std::string_view message)
    {
        std::lock_guard lock(mMutex);

        // create app log message
        auto time = system_clock::to_time_t(system_clock::now());
        std::tm timeInfo;
        localtime_s(&timeInfo, &time);
        std::ostringstream messageFile;
        messageFile << std::put_time(&timeInfo, "%H:%M:%S ");
        std::string messageLower;
        switch (level)
        {
        case DebugLog::LogLevel::Error:
            messageFile << "[Error] ";
            messageLower = "[error] ";
            break;
        case DebugLog::LogLevel::Warning:
            messageFile << "[Warning] ";
            messageLower = "[warning] ";
            break;
        case DebugLog::LogLevel::Info:
            messageFile << "[Info] ";
            messageLower = "[info] ";
            break;
        case DebugLog::LogLevel::Detail:
            messageFile << "[Detail] ";
            messageLower = "[detail] ";
            break;
        default:
            messageFile << "[Log] ";
            messageLower = "[log] ";
            break;
        }
        if (mLogFile.is_open())
        {
            mLogFile << messageFile.str() << message << "\n";
            if (level == DebugLog::LogLevel::Error)
            {
                mLogFile.flush();
            }
        }
        std::transform(message.begin(), message.end(), std::back_inserter(messageLower), [](char c) { return std::tolower(c); });

        // the log keeps the most recent messages, the oldest one makes room for a new one, the log file has them all
        if (mAppLog.size() >= cMaxMessages)
        {
            if (PassesFilter(mAppLog.front()) && !mFilteredAppLog.empty())
            {
                mFilteredAppLog.pop_front();
            }
            mAppLog.pop_front();
        }

        // append to app log
        AppLogMessage appLogMessage = { level, std::string(message), messageLower };
        mAppLog.push_back(appLogMessage);
        AddMessageFiltered(appLogMessage);
        if (appLogMessage.level != DebugLog::LogLevel::Detail)
        {
            mStatus = appLogMessage;
        }
    }

    /// print status
    void PrintStatus()
    {
        std::lock_guard lock(mMutex);
        PrintLog(mStatus);
    }

    /// return editor log window visibility
    bool Visible()
    {
        return mWindowOpen;
    }

    /// set editor log window visibility
    void Show(bool visible)
    {
        mWindowOpen = visible;
    }

private:
    /// app log message type
    struct AppLogMessage
    {
        /// log level
        DebugLog::LogLevel level;

        /// log message
        std::string message;

        /// lowercase version of the message
        std::string messageLower;
    };

    /// print log
    void PrintLog(AppLogMessage &appLogMessage)
    {
        ImVec4 labelColor = ImGuiLib::gLogLevelColors[static_cast<size_t>(appLogMessage.level)];
        switch (appLogMessage.level)
        {
        case DebugLog::LogLevel::Error:
            ImGui::TextColored(labelColor, "[Error]");
            break;
        case DebugLog::LogLevel::Warning:
            ImGui::TextColored(labelColor, "[Warning]");
            break;
        case DebugLog::LogLevel::Info:
            ImGui::TextColored(labelColor, "[Info]");
            break;
        case DebugLog::LogLevel::Detail:
            ImGui::TextColored(labelColor, "[Detail]");
            break;
        default:
            ImGui::TextUnformatted("[Log]");
            break;
        }
        ImGui::SameLine();
        ImGui::TextUnformatted(appLogMessage.message.c_str());
    }

    /// whether a message passes the current log level and filter
    bool PassesFilter(const AppLogMessage &message) const
    {
        bool logLevel = (static_cast<int>(message.level) >= mCurrentLogLevel);
        bool filter = mCurrentFilter.empty() || (message.messageLower.find(mFilterLower) != std::string::npos);
        return logLevel && filter;
    }

    /// add message to filtered log if it passes the filter
    void AddMessageFiltered(const AppLogMessage &message)
    {
        if (PassesFilter(message))
        {
            mFilteredAppLog.push_back(message);
        }
    }

    /// clear logs/filter
    void Clear()
    {
        mAppLog.clear();
        mFilteredAppLog.clear();
        mCurrentFilter.clear();
    }

    /// set filter
    bool SetFilter(int currentLogLevel, const char *inputFilter)
    {
        if ((mCurrentLogLevel != currentLogLevel) || (mCurrentFilter != inputFilter))
        {
            mCurrentLogLevel = currentLogLevel;
            mCurrentFilter = inputFilter;
            mFilterLower.resize(mCurrentFilter.size());
            std::transform(mCurrentFilter.begin(), mCurrentFilter.end(), mFilterLower.begin(), [](char c) { return std::tolower(c); });
            mFilteredAppLog.clear();
            for (const AppLogMessage &message : mAppLog)
            {
                AddMessageFiltered(message);
            }
            return true;
        }
        return false;
    }

    /// editor log dialog name
    inline static const char *sName = "Log";

    /// guards the log file, the messages and the status, they are written by any thread that logs and read by the one that draws
    std::mutex mMutex;

    /// log file
    std::ofstream mLogFile;

    /// window open
    bool mWindowOpen;

    /// auto scroll, keep scrolling if already at the bottom.
    bool mAutoScroll;

    /// current log level
    int mCurrentLogLevel;

    /// current filter
    std::string mCurrentFilter;

    /// lowercase version of the current filter
    std::string mFilterLower;

    /// most messages the log keeps, the oldest are dropped
    static constexpr size_t cMaxMessages = 10000;

    /// app log messages, the most recent ones
    std::deque<AppLogMessage> mAppLog;

    /// app log messages that pass the current log level and filter, in the same order
    std::deque<AppLogMessage> mFilteredAppLog;

    /// last status message
    AppLogMessage mStatus = { DebugLog::LogLevel::Count, std::string(), std::string() };
};

//==============================================================================================================================================================================

/// constructs editor
EditorLog::EditorLog(const std::string &logFilename) : mImpl(EditorLog::Impl::MakeUniquePtr(logFilename)) {}

/// destructor
EditorLog::~EditorLog() = default;

/// creates a smart pointer version of the editor log
EditorLogPtr EditorLog::MakePtr(const std::string &logFilename)
{
    return EditorLogPtr(new EditorLog(logFilename));
}

/// editor log dialog name
const char *EditorLog::Name()
{
    return Impl::Name();
}

/// run editor log
void EditorLog::Run()
{
    mImpl->Run();
}

/// add message to editor log
void EditorLog::AddMessage(DebugLog::LogLevel level, std::string_view message)
{
    mImpl->AddMessage(level, message);
}

/// print status
void EditorLog::PrintStatus()
{
    mImpl->PrintStatus();
}

/// return editor log window visibility
bool EditorLog::Visible()
{
    return mImpl->Visible();
}

/// set editor log window visibility
void EditorLog::Show(bool visible)
{
    mImpl->Show(visible);
}
#endif
