//
// Created by apostoldaniel854 on 9/7/25.
//

#ifndef SOITROWS_PAGE_H
#define SOITROWS_PAGE_H

#endif //SOITROWS_PAGE_H

#pragma once

#include <cstdint>
#include <array>
#include <optional>
#include <cstring>
#include <numeric>
#include <exception>
#include <iostream>
#include <algorithm>
#include <stdexcept>

inline constexpr size_t PAGE_SIZE = 4096;
inline constexpr size_t RECORD_SIZE = 128;
inline constexpr size_t RECORDS_PER_PAGE = 31;
inline constexpr size_t HEADER_SIZE = 32;

struct PageHeader {
    uint32_t page_id;           // 4 bytes
    uint8_t page_type;          // 1 byte (0 = data page)
    uint16_t record_count;      // 2 bytes (0-31)
    uint32_t next_free_page;    // 4 bytes (for free page linking)
    uint32_t checksum;          // 4 bytes
    uint8_t reserved[17];       // 17 bytes - pad to 32 bytes
} __attribute__((packed));

class Page {
private:
    PageHeader header{};
    std::array<uint8_t, PAGE_SIZE - HEADER_SIZE> data{};

public:
    explicit Page(uint32_t page_id);

    [[nodiscard]] bool can_insert() const;
    std::optional<uint16_t> insert_record(const std::array<uint8_t, RECORD_SIZE>& record);

    void update_checksum();

    bool verify_checksum() const;

    [[nodiscard]] std::optional<std::array<uint8_t, RECORD_SIZE>> get_record(uint16_t slot) const;

    // Serialization
    void serialize(uint8_t* buffer) const;
    static Page deserialize(const uint8_t* buffer);

    [[nodiscard]] std::array<uint8_t, PAGE_SIZE> to_bytes() const;
    static Page from_bytes(const std::array<uint8_t, PAGE_SIZE>& buffer);
    // Getters
    [[nodiscard]] uint32_t get_page_id() const { return header.page_id; }
    [[nodiscard]] uint16_t get_record_count() const { return header.record_count; }
    void print_info() const;
    [[nodiscard]] bool is_full() const;
    [[nodiscard]] double get_utilization() const;
};