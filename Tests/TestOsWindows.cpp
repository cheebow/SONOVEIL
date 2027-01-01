#include "TestOs.h"

#include <cerrno>

#ifndef NOMINMAX
 #define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>

namespace testos
{
int nativeError (int posixError) noexcept
{
    switch (posixError)
    {
        case EWOULDBLOCK: return ERROR_LOCK_VIOLATION;
        case ENOTSUP:     return ERROR_NOT_SUPPORTED;
        case EOPNOTSUPP:  return ERROR_INVALID_FUNCTION;
        case ENOLCK:      return ERROR_NO_SYSTEM_RESOURCES;
        case EIO:         return ERROR_IO_DEVICE;
        default:          return 0;
    }
}

bool createObstacle (const juce::File& f) { return ::CreateDirectoryW (f.getFullPathName().toWideCharPointer(), nullptr) != 0; }
bool obstacleIsIntact (const juce::File& f) { return f.isDirectory() && f.getNumberOfChildFiles (juce::File::findFilesAndDirectories) == 0; }
bool removeObstacle (const juce::File& f) { return ::RemoveDirectoryW (f.getFullPathName().toWideCharPointer()) != 0; }

bool lockAndKeep (const juce::File& lockFile)
{
    const HANDLE handle = ::CreateFileW (lockFile.getFullPathName().toWideCharPointer(), GENERIC_READ | GENERIC_WRITE,
                                         FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE) return false;
    OVERLAPPED firstByte {}; // the byte CheebowAudioKit's FolderLock locks
    return ::LockFileEx (handle, LOCKFILE_EXCLUSIVE_LOCK, 0, 1, 0, &firstByte) != 0;
}

UnchangeableFile::UnchangeableFile (const juce::File& f) : file (f)
{
    const HANDLE h = ::CreateFileW (file.getFullPathName().toWideCharPointer(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    works = h != INVALID_HANDLE_VALUE;
    if (works) handle = reinterpret_cast<std::intptr_t> (h);
}
UnchangeableFile::~UnchangeableFile()
{
    if (works) ::CloseHandle (reinterpret_cast<HANDLE> (handle));
}

juce::StringArray commandLineArguments (int, char**)
{
    juce::StringArray all;
    int count = 0;
    if (LPWSTR* wide = ::CommandLineToArgvW (::GetCommandLineW(), &count))
    {
        for (int i = 0; i < count; ++i) all.add (juce::String (wide[i]));
        ::LocalFree (wide);
    }
    return all;
}

void runMessageLoop (double seconds, bool returnAfterOne)
{
    const auto end = juce::Time::getMillisecondCounterHiRes() + seconds * 1000.0;
    for (;;)
    {
        MSG message;
        while (::PeekMessageW (&message, nullptr, 0, 0, PM_REMOVE))
        {
            ::TranslateMessage (&message);
            ::DispatchMessageW (&message);
            if (returnAfterOne) return;
            if (juce::Time::getMillisecondCounterHiRes() >= end) return; // (a message that posts the next one does not keep the loop here)
        }
        const auto left = end - juce::Time::getMillisecondCounterHiRes();
        if (left <= 0.0) return;
        ::MsgWaitForMultipleObjects (0, nullptr, FALSE, (DWORD) juce::jlimit (1.0, 10.0, left), QS_ALLINPUT);
    }
}
} // namespace testos
