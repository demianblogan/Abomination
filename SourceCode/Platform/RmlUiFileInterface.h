#pragma once

#include <RmlUi/Core/FileInterface.h>

namespace Abomination::Platform
{
    // How RmlUi, the library of the game interface, opens its files (the fonts, the documents, their style sheets).
    // Without it RmlUi uses fopen, which on Windows reads the name of the file in the code page of the system, not in
    // UTF-8: the game in a folder "Привет" could not open its fonts and did not start. Here a file is a std::ifstream
    // opened by a std::filesystem::path made from the UTF-8 name RmlUi gives, which Windows opens by its wide (UTF-16)
    // name: any folder works.
    //
    // A file handle of RmlUi is a number; here it is the address of the std::ifstream, created in Open and deleted in
    // Close.
    class RmlUiFileInterface final : public Rml::FileInterface
    {
    public:
        // Returns 0 if the file cannot be opened, as RmlUi expects.
        Rml::FileHandle Open(const Rml::String& path) override;
        void Close(Rml::FileHandle file) override;

        // Reads up to size bytes into buffer; returns how many were read.
        size_t Read(void* buffer, size_t size, Rml::FileHandle file) override;

        // origin is SEEK_SET, SEEK_CUR or SEEK_END, as for fseek.
        bool Seek(Rml::FileHandle file, long offset, int origin) override;
        size_t Tell(Rml::FileHandle file) override;
    };
}
