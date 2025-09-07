//
// Created by apostoldaniel854 on 9/7/25.
//

#include "FileManager.h"

FileManager::FileManager(const std::string& filename)
    : db_filename(filename), next_page_id(0) {

    bool file_exists = std::filesystem::exists(filename);

    if (file_exists) {
        // Open existing file
        file.open(filename, std::ios::in | std::ios::out | std::ios::binary);
        if (!file.is_open()) {
            throw std::runtime_error("Failed to open existing database file: " + filename);
        }
        read_file_header();
        std::cout << "Opened existing database: " << filename
                  << " with " << next_page_id << " pages\n";
    } else {
        // Create new file
        file.open(filename, std::ios::in | std::ios::out | std::ios::binary | std::ios::trunc);
        if (!file.is_open()) {
            throw std::runtime_error("Failed to create database file: " + filename);
        }
        next_page_id = 0;
        write_file_header();
        std::cout << "Created new database: " << filename << "\n";
    }
}

FileManager::~FileManager() {
    if (file.is_open()) {
        flush();
        file.close();
    }
}

void FileManager::read_file_header() {
    file.seekg(0);
    FileHeader header;
    file.read(reinterpret_cast<char*>(&header), sizeof(FileHeader));

    if (!file.good()) {
        throw std::runtime_error("Failed to read file header");
    }

    if (header.magic_number != MAGIC_NUMBER) {
        throw std::runtime_error("Invalid file format - magic number mismatch");
    }

    if (header.version != VERSION) {
        throw std::runtime_error("Unsupported file version: " + std::to_string(header.version));
    }

    next_page_id = header.next_page_id;
}

void FileManager::write_file_header() {
    FileHeader header;
    header.magic_number = MAGIC_NUMBER;
    header.version = VERSION;
    header.total_pages = next_page_id;
    header.next_page_id = next_page_id;
    std::memset(header.reserved, 0, sizeof(header.reserved));

    file.seekp(0);
    file.write(reinterpret_cast<const char*>(&header), sizeof(FileHeader));
    file.flush();

    if (!file.good()) {
        throw std::runtime_error("Failed to write file header");
    }
}

size_t FileManager::get_page_offset(uint32_t page_id) const {
    return FILE_HEADER_SIZE + (static_cast<size_t>(page_id) * PAGE_SIZE);
}

Page FileManager::read_page(uint32_t page_id) {
    if (!page_exists(page_id)) {
        throw std::runtime_error("Page " + std::to_string(page_id) + " does not exist");
    }

    size_t offset = get_page_offset(page_id);
    file.seekg(offset);

    std::array<uint8_t, PAGE_SIZE> buffer;
    file.read(reinterpret_cast<char*>(buffer.data()), PAGE_SIZE);

    if (!file.good()) {
        throw std::runtime_error("Failed to read page " + std::to_string(page_id));
    }

    return Page::from_bytes(buffer);
}

void FileManager::write_page(const Page& page) {
    uint32_t page_id = page.get_page_id();
    size_t offset = get_page_offset(page_id);

    // Ensure we have space for this page
    if (page_id >= next_page_id) {
        next_page_id = page_id + 1;
        write_file_header(); // Update metadata
    }

    file.seekp(offset);
    auto buffer = page.to_bytes();
    file.write(reinterpret_cast<const char*>(buffer.data()), PAGE_SIZE);

    if (!file.good()) {
        throw std::runtime_error("Failed to write page " + std::to_string(page_id));
    }
}

uint32_t FileManager::allocate_new_page() {
    uint32_t new_page_id = next_page_id++;
    write_file_header(); // Update metadata immediately
    return new_page_id;
}

bool FileManager::page_exists(uint32_t page_id) const {
    return page_id < next_page_id;
}

void FileManager::flush() {
    write_file_header(); // Ensure metadata is current
    file.flush();
}

void FileManager::print_file_info() const {
    std::cout << "Database File: " << db_filename << "\n"
              << "Total Pages: " << next_page_id << "\n"
              << "File Size: " << (FILE_HEADER_SIZE + next_page_id * PAGE_SIZE) << " bytes\n"
              << "Data Size: " << (next_page_id * PAGE_SIZE) << " bytes\n";
}