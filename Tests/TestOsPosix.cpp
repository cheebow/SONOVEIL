#include "TestOs.h"

#include <CoreFoundation/CoreFoundation.h>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

namespace testos
{
int nativeError (int posixError) noexcept { return posixError; }

bool createObstacle (const juce::File& f) { return ::symlink ("/nonexistent/sonoveil-6f7", f.getFullPathName().toRawUTF8()) == 0; }
bool obstacleIsIntact (const juce::File& f)
{
    struct stat link {};
    return ::lstat (f.getFullPathName().toRawUTF8(), &link) == 0 && S_ISLNK (link.st_mode);
}
bool removeObstacle (const juce::File& f) { return ::unlink (f.getFullPathName().toRawUTF8()) == 0; }

bool lockAndKeep (const juce::File& lockFile)
{
    const int handle = ::open (lockFile.getFullPathName().toRawUTF8(), O_RDWR | O_CREAT | O_CLOEXEC, 0644);
    return handle >= 0 && ::flock (handle, LOCK_EX) == 0;
}

UnchangeableFile::UnchangeableFile (const juce::File& f) : file (f)
{
    works = ::chmod (file.getParentDirectory().getFullPathName().toRawUTF8(), 0555) == 0;
}
UnchangeableFile::~UnchangeableFile() { ::chmod (file.getParentDirectory().getFullPathName().toRawUTF8(), 0755); }

juce::StringArray commandLineArguments (int argc, char** argv)
{
    juce::StringArray all;
    for (int i = 0; i < argc; ++i) all.add (juce::String::fromUTF8 (argv[i]));
    return all;
}

void runMessageLoop (double seconds, bool returnAfterOne) { CFRunLoopRunInMode (kCFRunLoopDefaultMode, seconds, returnAfterOne); }
} // namespace testos
