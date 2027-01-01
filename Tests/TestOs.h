// The few things the tests ask of the operating system. What must happen (the expectations) is in the tests and is the same on
// every system; here are only the means. TestOsPosix.cpp: macOS, the calls the tests made themselves before. TestOsWindows.cpp:
// Windows (D-107).
#pragma once

#include <juce_core/juce_core.h>

#include <cstdint>

namespace testos
{
// The value for FileFaults::lockError that means what this errno means: itself, or on Windows the GetLastError() code that
// CheebowAudioKit tells apart in the same way. 0 (nothing is injected, so the test fails) for one that is not in the list.
int nativeError (int posixError) noexcept;

// Something that takes a file name but is no file to the preset folder's scan: a link that leads nowhere; a folder on Windows.
bool createObstacle (const juce::File&);
bool obstacleIsIntact (const juce::File&);
bool removeObstacle (const juce::File&);

// Takes the lock CheebowAudioKit's FolderLock takes, without using it, and never releases it (the process ends with it).
bool lockAndKeep (const juce::File& lockFile);

// While it lives, the file can be read but neither replaced nor deleted. macOS: its folder is not writable. Windows: it is open
// in a way that shares reading only.
class UnchangeableFile
{
public:
    explicit UnchangeableFile (const juce::File&);
    ~UnchangeableFile();
    bool active() const noexcept { return works; }

private:
    juce::File file;
    std::intptr_t handle = -1;
    bool works = false;
    JUCE_DECLARE_NON_COPYABLE (UnchangeableFile)
};

// The arguments with the program's name first, as argv, in UTF-8 on every system.
juce::StringArray commandLineArguments (int argc, char** argv);

// Runs the message thread's loop (the test program has none of its own) for this long, or until it has handled one thing.
// macOS: CFRunLoopRunInMode. Windows: takes this thread's messages and delivers them.
void runMessageLoop (double seconds, bool returnAfterOne = false);
} // namespace testos
