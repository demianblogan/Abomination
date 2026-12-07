#include "Platform/RmlUiFileInterface.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string_view>

namespace Abomination::Platform
{
    namespace
    {
        std::ifstream& ToStream(Rml::FileHandle file)
        {
            return *reinterpret_cast<std::ifstream*>(file);
        }
    }

    Rml::FileHandle RmlUiFileInterface::Open(const Rml::String& path)
    {
        // The name is UTF-8; char8_t tells std::filesystem to decode it as UTF-8, not in the system code page.
        const std::u8string_view name(reinterpret_cast<const char8_t*>(path.data()), path.size());
        auto* stream = new std::ifstream(std::filesystem::path(name), std::ios::binary);
        if (!stream->is_open())
        {
            delete stream;
            return 0;
        }
        return reinterpret_cast<Rml::FileHandle>(stream);
    }

    void RmlUiFileInterface::Close(Rml::FileHandle file)
    {
        delete reinterpret_cast<std::ifstream*>(file);
    }

    size_t RmlUiFileInterface::Read(void* buffer, size_t size, Rml::FileHandle file)
    {
        std::ifstream& stream = ToStream(file);
        stream.read(static_cast<char*>(buffer), static_cast<std::streamsize>(size));
        // gcount: how many bytes the last read got. A read past the end sets the end-of-file and fail flags; they are
        // cleared so that a Seek after it still works, as with fread and fseek.
        const auto count = static_cast<size_t>(stream.gcount());
        stream.clear();
        return count;
    }

    bool RmlUiFileInterface::Seek(Rml::FileHandle file, long offset, int origin)
    {
        std::ifstream& stream = ToStream(file);
        const std::ios::seekdir direction = origin == SEEK_SET ? std::ios::beg
                                            : origin == SEEK_END ? std::ios::end
                                                                 : std::ios::cur;
        stream.seekg(offset, direction);
        const bool isMoved = !stream.fail();
        stream.clear();
        return isMoved;
    }

    size_t RmlUiFileInterface::Tell(Rml::FileHandle file)
    {
        return static_cast<size_t>(ToStream(file).tellg());
    }
}
