/*
    Scan Tailor - Interactive post-processing tool for scanned pages.

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "FreeMemory.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#include <algorithm>
#include <fstream>
#include <limits>
#include <string>
#endif

#ifndef _WIN32
namespace
{

// A container with a memory limit still shows the memory of the host in /proc/meminfo.
uint64_t freeContainerMemory(std::string const& dir, char const* limit_file, char const* usage_file, char const* cache_key)
{
    uint64_t limit = 0;
    uint64_t usage = 0;
    // Without a limit, the file is missing or has the text "max", and both stop this read.
    if (!(std::ifstream(dir + limit_file) >> limit) || !(std::ifstream(dir + usage_file) >> usage))
    {
        return std::numeric_limits<uint64_t>::max();
    }

    // The usage includes the file cache, which Linux gives back to programs.
    std::ifstream stat(dir + "memory.stat");
    std::string key;
    uint64_t value = 0;
    while (stat >> key >> value)
    {
        if (key == cache_key)
        {
            usage -= std::min(usage, value);
            break;
        }
    }
    return limit > usage ? limit - usage : 1;
}

} // anonymous namespace
#endif

uint64_t freeMemoryBytes()
{
#ifdef _WIN32
    MEMORYSTATUSEX status;
    status.dwLength = sizeof(status);
    if (!GlobalMemoryStatusEx(&status))
    {
        return 0;
    }
    // Windows refuses an allocation above the commit limit, also when physical memory is free.
    return status.ullAvailPhys < status.ullAvailPageFile ? status.ullAvailPhys : status.ullAvailPageFile;
#else
    // MemAvailable includes the file cache, which Linux gives back to programs.
    std::ifstream meminfo("/proc/meminfo");
    std::string key;
    uint64_t kib = 0;
    while (meminfo >> key >> kib)
    {
        if (key == "MemAvailable:")
        {
            return std::min({
                kib * 1024,
                freeContainerMemory("/sys/fs/cgroup/", "memory.max", "memory.current", "inactive_file"),
                freeContainerMemory(
                    "/sys/fs/cgroup/memory/", "memory.limit_in_bytes", "memory.usage_in_bytes", "total_inactive_file"
                )
            });
        }
        meminfo.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    }

    // Other systems have no common call for free memory, so use half of all the memory.
    long const pages = sysconf(_SC_PHYS_PAGES);
    long const page_size = sysconf(_SC_PAGESIZE);
    return pages > 0 && page_size > 0 ? static_cast<uint64_t>(pages) * static_cast<uint64_t>(page_size) / 2 : 0;
#endif
}
