//
// Created by apostoldaniel854 on 9/7/25.
//

#ifndef SOITROWS_FILEMANAGER_H
#define SOITROWS_FILEMANAGER_H

#endif //SOITROWS_FILEMANAGER_H


#include "Page.h"

#include <fstream>
#include <string>
#include <stdexcept>
#include <filesystem>

class FileManager {
private:
    std::string db_filename;
    std::fstream file;
    uint32_t next_page_id;

    // File header structure (stored at beginning of file)
    struct FileHeader {
        uint32_t magic_number;      // 4 bytes - file format identifier
        uint32_t version;           // 4 bytes - file format version
        uint32_t total_pages;       // 4 bytes - number of pages in file
        uint32_t next_page_id;      // 4 bytes - next available page ID
        uint8_t reserved[16];       // 16 bytes - for future use
    } __attribute__((packed));

    static constexpr uint32_t MAGIC_NUMBER = 0xDEADBEEF;
    static constexpr uint32_t VERSION = 1;
    static constexpr size_t FILE_HEADER_SIZE = sizeof(FileHeader);

    void read_file_header();
    void write_file_header();
    size_t get_page_offset(uint32_t page_id) const;

public:
    FileManager(const std::string& filename);
    ~FileManager();

    // Core operations
    Page read_page(uint32_t page_id);
    void write_page(const Page& page);
    uint32_t allocate_new_page();

    // Metadata operations
    uint32_t get_total_pages() const { return next_page_id; }
    bool page_exists(uint32_t page_id) const;
    void flush();

    // Utility
    void print_file_info() const;
};
