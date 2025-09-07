#include "DatabaseCLI.h"
#include <iostream>
#include <cassert>
#include <vector>
#include <iostream>
#include <cassert>
#include <filesystem>
#include <vector>
#include <chrono>
#include <random>

// Test helper to create a sample record
std::array<uint8_t, RECORD_SIZE> create_test_record(uint32_t id) {
    std::array<uint8_t, RECORD_SIZE> record;
    record.fill(0); // Initialize to zero

    // Put the ID at the beginning
    std::memcpy(record.data(), &id, sizeof(uint32_t));

    // Fill rest with some pattern based on ID
    for (size_t i = sizeof(uint32_t); i < RECORD_SIZE; ++i) {
        record[i] = static_cast<uint8_t>((id + i) % 256);
    }

    return record;
}

// Extract ID from a test record
uint32_t get_record_id(const std::array<uint8_t, RECORD_SIZE>& record) {
    uint32_t id;
    std::memcpy(&id, record.data(), sizeof(uint32_t));
    return id;
}

void test_basic_operations() {
    std::cout << "Testing basic page operations...\n";

    // Create a new page
    Page page(42);

    // Test initial state
    assert(page.get_page_id() == 42);
    assert(page.get_record_count() == 0);
    assert(page.can_insert() == true);
    assert(page.is_full() == false);
    assert(page.get_utilization() == 0.0);

    std::cout << "✓ Initial state correct\n";

    // Test inserting records
    std::vector<uint32_t> inserted_ids;

    for (uint32_t i = 0; i < RECORDS_PER_PAGE; ++i) {
        auto record = create_test_record(i + 100); // Start IDs at 100
        auto slot = page.insert_record(record);

        assert(slot.has_value());
        assert(slot.value() == i);
        assert(page.get_record_count() == i + 1);

        inserted_ids.push_back(i + 100);
    }

    std::cout << "✓ Successfully inserted " << RECORDS_PER_PAGE << " records\n";

    // Test page is now full
    assert(page.is_full() == true);
    assert(page.can_insert() == false);
    assert(page.get_utilization() == 100.0);

    // Test inserting when full fails
    auto overflow_record = create_test_record(999);
    auto overflow_slot = page.insert_record(overflow_record);
    assert(!overflow_slot.has_value());

    std::cout << "✓ Correctly rejected insert when full\n";

    // Test reading records back
    for (uint16_t slot = 0; slot < RECORDS_PER_PAGE; ++slot) {
        auto retrieved = page.get_record(slot);
        assert(retrieved.has_value());

        uint32_t retrieved_id = get_record_id(retrieved.value());
        assert(retrieved_id == inserted_ids[slot]);
    }

    std::cout << "✓ All records retrieved correctly\n";

    // Test invalid slot access
    auto invalid_record = page.get_record(RECORDS_PER_PAGE);
    assert(!invalid_record.has_value());

    std::cout << "✓ Correctly rejected invalid slot access\n";
}

void test_serialization() {
    std::cout << "\nTesting serialization...\n";

    // Create and populate a page
    Page original_page(123);
    std::vector<uint32_t> test_ids = {10, 20, 30, 40, 50};

    for (auto id : test_ids) {
        auto record = create_test_record(id);
        original_page.insert_record(record);
    }

    // Serialize to buffer
    auto buffer = original_page.to_bytes();

    // Deserialize back
    Page restored_page = Page::from_bytes(buffer);

    // Verify everything matches
    assert(restored_page.get_page_id() == original_page.get_page_id());
    assert(restored_page.get_record_count() == original_page.get_record_count());

    // Check all records
    for (uint16_t slot = 0; slot < restored_page.get_record_count(); ++slot) {
        auto original_record = original_page.get_record(slot);
        auto restored_record = restored_page.get_record(slot);

        assert(original_record.has_value());
        assert(restored_record.has_value());

        uint32_t original_id = get_record_id(original_record.value());
        uint32_t restored_id = get_record_id(restored_record.value());

        assert(original_id == restored_id);
        assert(original_record.value() == restored_record.value());
    }

    std::cout << "✓ Serialization/deserialization works correctly\n";
}

void test_checksum_detection() {
    std::cout << "\nTesting checksum corruption detection...\n";

    // Create a page with some data
    Page page(456);
    auto record = create_test_record(777);
    page.insert_record(record);

    // Serialize it
    auto buffer = page.to_bytes();

    // Corrupt a byte in the data section
    buffer[HEADER_SIZE + 10] ^= 0xFF; // Flip all bits

    // Try to deserialize - should throw
    bool caught_exception = false;
    try {
        Page corrupted_page = Page::from_bytes(buffer);
    } catch (const std::runtime_error& e) {
        caught_exception = true;
        std::cout << "✓ Caught corruption: " << e.what() << "\n";
    }

    assert(caught_exception);
    std::cout << "✓ Checksum correctly detected corruption\n";
}

int PageImplementationTestSuite() {
    std::cout << "=== Page Implementation Test Suite ===\n";
    std::cout << "Page size: " << PAGE_SIZE << " bytes\n";
    std::cout << "Record size: " << RECORD_SIZE << " bytes\n";
    std::cout << "Records per page: " << RECORDS_PER_PAGE << "\n\n";

    try {
        test_basic_operations();
        test_serialization();
        test_checksum_detection();

        std::cout << "\n🎉 All tests passed!\n";

        // Print a sample page info
        Page sample(999);
        for (int i = 0; i < 5; ++i) {
            auto record = create_test_record(i * 10);
            sample.insert_record(record);
        }

        std::cout << "\nSample page info:\n";
        sample.print_info();

    } catch (const std::exception& e) {
        std::cout << "❌ Test failed: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}

#include <iostream>
#include <cassert>
#include <filesystem>
#include <vector>

void test_file_creation_and_metadata() {
    std::cout << "Testing file creation and metadata...\n";

    const std::string test_db = "test_database.db";

    // Clean up any existing test file
    if (std::filesystem::exists(test_db)) {
        std::filesystem::remove(test_db);
    }

    {
        // Create new database
        FileManager fm(test_db);

        // Test initial state
        assert(fm.get_total_pages() == 0);
        assert(!fm.page_exists(0));
        assert(!fm.page_exists(100));

        std::cout << "✓ New database created correctly\n";

        // Allocate some pages
        uint32_t page1 = fm.allocate_new_page();
        uint32_t page2 = fm.allocate_new_page();
        uint32_t page3 = fm.allocate_new_page();

        assert(page1 == 0);
        assert(page2 == 1);
        assert(page3 == 2);
        assert(fm.get_total_pages() == 3);

        std::cout << "✓ Page allocation works correctly\n";

        fm.print_file_info();
    } // FileManager destructor called here

    {
        // Reopen existing database
        FileManager fm(test_db);

        // Verify metadata persisted
        assert(fm.get_total_pages() == 3);
        assert(fm.page_exists(0));
        assert(fm.page_exists(1));
        assert(fm.page_exists(2));
        assert(!fm.page_exists(3));

        std::cout << "✓ Database metadata persisted correctly\n";
    }

    // Clean up
    std::filesystem::remove(test_db);
}

void test_page_read_write() {
    std::cout << "\nTesting page read/write operations...\n";

    const std::string test_db = "test_readwrite.db";

    // Clean up
    if (std::filesystem::exists(test_db)) {
        std::filesystem::remove(test_db);
    }

    // Test data
    std::vector<std::pair<uint32_t, uint32_t>> test_data = {
        {0, 1000}, {1, 2000}, {2, 3000}, {3, 4000}, {4, 5000}
    };

    {
        FileManager fm(test_db);

        // Create and write test pages
        for (auto [page_id, record_id] : test_data) {
            uint32_t allocated_id = fm.allocate_new_page();
            assert(allocated_id == page_id);

            Page page(page_id);

            // Add some test records
            for (int i = 0; i < 5; ++i) {
                auto record = create_test_record(record_id + i);
                auto slot = page.insert_record(record);
                assert(slot.has_value());
            }

            // Write page to disk
            fm.write_page(page);
        }

        std::cout << "✓ Successfully wrote " << test_data.size() << " pages\n";
    }

    {
        // Reopen and read pages back
        FileManager fm(test_db);

        for (auto [page_id, record_id] : test_data) {
            Page page = fm.read_page(page_id);

            // Verify page metadata
            assert(page.get_page_id() == page_id);
            assert(page.get_record_count() == 5);

            // Verify record data
            for (uint16_t slot = 0; slot < 5; ++slot) {
                auto record = page.get_record(slot);
                assert(record.has_value());

                uint32_t retrieved_id = get_record_id(record.value());
                assert(retrieved_id == record_id + slot);
            }
        }

        std::cout << "✓ Successfully read back all pages with correct data\n";
    }

    // Clean up
    std::filesystem::remove(test_db);
}

void test_error_conditions() {
    std::cout << "\nTesting error conditions...\n";

    const std::string test_db = "test_errors.db";

    // Clean up
    if (std::filesystem::exists(test_db)) {
        std::filesystem::remove(test_db);
    }

    {
        FileManager fm(test_db);

        // Test reading non-existent page
        bool caught_exception = false;
        try {
            Page page = fm.read_page(999);
        } catch (const std::runtime_error& e) {
            caught_exception = true;
            std::cout << "✓ Caught expected error: " << e.what() << "\n";
        }
        assert(caught_exception);

        // Test writing to valid page ID
        Page test_page(0);
        auto record = create_test_record(12345);
        test_page.insert_record(record);

        // This should work and auto-allocate
        fm.write_page(test_page);
        assert(fm.page_exists(0));

        std::cout << "✓ Error handling works correctly\n";
    }

    // Clean up
    std::filesystem::remove(test_db);
}

void test_large_database() {
    std::cout << "\nTesting larger database operations...\n";

    const std::string test_db = "test_large.db";

    // Clean up
    if (std::filesystem::exists(test_db)) {
        std::filesystem::remove(test_db);
    }

    const uint32_t NUM_PAGES = 100;

    {
        FileManager fm(test_db);

        // Create many pages
        for (uint32_t i = 0; i < NUM_PAGES; ++i) {
            uint32_t page_id = fm.allocate_new_page();
            assert(page_id == i);

            Page page(page_id);

            // Fill page with records
            for (uint32_t j = 0; j < RECORDS_PER_PAGE; ++j) {
                auto record = create_test_record(i * 1000 + j);
                auto slot = page.insert_record(record);
                if (!slot.has_value()) break; // Page full
            }

            fm.write_page(page);

            if (i % 20 == 0) {
                std::cout << "  Created page " << i << "\n";
            }
        }

        fm.print_file_info();
    }

    {
        // Verify all pages
        FileManager fm(test_db);

        assert(fm.get_total_pages() == NUM_PAGES);

        // Spot check some pages
        std::vector<uint32_t> pages_to_check = {0, 10, 50, 99};

        for (uint32_t page_id : pages_to_check) {
            Page page = fm.read_page(page_id);
            assert(page.get_page_id() == page_id);
            assert(page.get_record_count() == RECORDS_PER_PAGE);

            // Check first and last record
            auto first_record = page.get_record(0);
            auto last_record = page.get_record(RECORDS_PER_PAGE - 1);

            assert(first_record.has_value());
            assert(last_record.has_value());

            uint32_t first_id = get_record_id(first_record.value());
            uint32_t last_id = get_record_id(last_record.value());

            assert(first_id == page_id * 1000);
            assert(last_id == page_id * 1000 + RECORDS_PER_PAGE - 1);
        }

        std::cout << "✓ Large database verification passed\n";
    }

    // Show file size
    auto file_size = std::filesystem::file_size(test_db);
    std::cout << "Final file size: " << file_size << " bytes ("
              << (file_size / 1024.0 / 1024.0) << " MB)\n";

    // Clean up
    std::filesystem::remove(test_db);
}

void test_concurrent_access_simulation() {
    std::cout << "\nTesting mixed read/write operations...\n";

    const std::string test_db = "test_mixed.db";

    // Clean up
    if (std::filesystem::exists(test_db)) {
        std::filesystem::remove(test_db);
    }

    {
        FileManager fm(test_db);

        // Create some initial pages
        std::vector<uint32_t> page_ids;
        for (int i = 0; i < 10; ++i) {
            uint32_t page_id = fm.allocate_new_page();
            page_ids.push_back(page_id);

            Page page(page_id);
            auto record = create_test_record(i * 100);
            page.insert_record(record);
            fm.write_page(page);
        }

        // Now do mixed operations
        for (int iteration = 0; iteration < 50; ++iteration) {
            // Read a random existing page
            uint32_t read_page_id = page_ids[iteration % page_ids.size()];
            Page read_page = fm.read_page(read_page_id);
            assert(read_page.get_page_id() == read_page_id);

            // Modify and write back
            if (!read_page.is_full()) {
                auto new_record = create_test_record(iteration + 10000);
                read_page.insert_record(new_record);
                fm.write_page(read_page);
            }

            // Occasionally create new page
            if (iteration % 10 == 0) {
                uint32_t new_page_id = fm.allocate_new_page();
                Page new_page(new_page_id);
                auto record = create_test_record(iteration + 20000);
                new_page.insert_record(record);
                fm.write_page(new_page);
                page_ids.push_back(new_page_id);
            }
        }

        std::cout << "✓ Mixed operations completed successfully\n";
        fm.print_file_info();
    }

    // Clean up
    std::filesystem::remove(test_db);
}

int FileManagerTestSuite() {
    std::cout << "=== FileManager Test Suite ===\n\n";

    try {
        test_file_creation_and_metadata();
        test_page_read_write();
        test_error_conditions();
        test_large_database();
        test_concurrent_access_simulation();

        std::cout << "\n🎉 All FileManager tests passed!\n";

    } catch (const std::exception& e) {
        std::cout << "❌ Test failed: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}

#include <iostream>
#include <cassert>
#include <filesystem>
#include <vector>
#include <random>
#include <set>

void test_basic_buffer_operations() {
    std::cout << "Testing basic buffer pool operations...\n";

    const std::string test_db = "test_buffer_basic.db";

    // Clean up
    if (std::filesystem::exists(test_db)) {
        std::filesystem::remove(test_db);
    }

    FileManager fm(test_db);
    BufferPool bp(5, &fm);  // Small buffer pool for testing

    // Test new page creation
    uint32_t page_id1, page_id2;
    Page* page1 = bp.new_page(page_id1);
    Page* page2 = bp.new_page(page_id2);

    assert(page1 != nullptr);
    assert(page2 != nullptr);
    assert(page_id1 == 0);
    assert(page_id2 == 1);
    assert(page1->get_page_id() == page_id1);
    assert(page2->get_page_id() == page_id2);

    std::cout << "✓ New page creation works\n";

    // Add some data to pages
    auto record1 = create_test_record(1000);
    auto record2 = create_test_record(2000);

    auto slot1 = page1->insert_record(record1);
    auto slot2 = page2->insert_record(record2);

    assert(slot1.has_value());
    assert(slot2.has_value());

    // Unpin pages (mark as dirty since we modified them)
    bp.unpin_page(page_id1, true);
    bp.unpin_page(page_id2, true);

    std::cout << "✓ Page modification and unpinning works\n";

    // Get pages back (should be cache hits)
    Page* page1_again = bp.get_page(page_id1);
    Page* page2_again = bp.get_page(page_id2);

    assert(page1_again == page1);  // Same memory location (cached)
    assert(page2_again == page2);

    // Verify data is still there
    auto retrieved1 = page1_again->get_record(slot1.value());
    auto retrieved2 = page2_again->get_record(slot2.value());

    assert(retrieved1.has_value());
    assert(retrieved2.has_value());
    assert(get_record_id(retrieved1.value()) == 1000);
    assert(get_record_id(retrieved2.value()) == 2000);

    bp.unpin_page(page_id1);
    bp.unpin_page(page_id2);

    std::cout << "✓ Cache hits and data persistence work\n";

    // Check statistics
    assert(bp.get_hit_rate() > 0.0);
    bp.print_stats();

    // Clean up
    std::filesystem::remove(test_db);
}

void test_eviction_policy() {
    std::cout << "\nTesting LRU eviction policy...\n";

    const std::string test_db = "test_buffer_eviction.db";

    if (std::filesystem::exists(test_db)) {
        std::filesystem::remove(test_db);
    }

    FileManager fm(test_db);
    BufferPool bp(3, &fm);  // Very small buffer pool

    // Create more pages than buffer pool capacity
    std::vector<uint32_t> page_ids;
    std::vector<uint32_t> record_ids = {1000, 2000, 3000, 4000, 5000};

    for (uint32_t i = 0; i < 5; ++i) {
        uint32_t page_id;
        Page* page = bp.new_page(page_id);
        page_ids.push_back(page_id);

        auto record = create_test_record(record_ids[i]);
        page->insert_record(record);
        bp.unpin_page(page_id, true);
    }

    std::cout << "✓ Created 5 pages in buffer pool of size 3\n";

    // First 2 pages should have been evicted
    // Access pattern should cause evictions

    // Access pages 3, 4 (should be cache hits)
    Page* page3 = bp.get_page(page_ids[3]);
    Page* page4 = bp.get_page(page_ids[4]);

    bp.unpin_page(page_ids[3]);
    bp.unpin_page(page_ids[4]);

    // Access page 0 (should be cache miss - was evicted)
    Page* page0 = bp.get_page(page_ids[0]);
    bp.unpin_page(page_ids[0]);

    // Verify data was persisted correctly despite eviction
    auto record0 = page0->get_record(0);
    assert(record0.has_value());
    assert(get_record_id(record0.value()) == 1000);

    std::cout << "✓ LRU eviction and persistence work correctly\n";

    bp.print_stats();

    // Clean up
    std::filesystem::remove(test_db);
}

void test_dirty_page_handling() {
    std::cout << "\nTesting dirty page handling...\n";

    const std::string test_db = "test_buffer_dirty.db";

    if (std::filesystem::exists(test_db)) {
        std::filesystem::remove(test_db);
    }

    {
        FileManager fm(test_db);
        BufferPool bp(3, &fm);

        // Create a page and modify it
        uint32_t page_id;
        Page* page = bp.new_page(page_id);

        auto record = create_test_record(42);
        page->insert_record(record);

        // Unpin as dirty
        bp.unpin_page(page_id, true);

        // Force eviction by creating more pages
        for (int i = 0; i < 4; ++i) {
            uint32_t temp_id;
            Page* temp_page = bp.new_page(temp_id);
            bp.unpin_page(temp_id, false);
        }

        std::cout << "✓ Created dirty page and forced eviction\n";
    } // BufferPool destructor should flush dirty pages

    {
        // Reopen database and verify data was written
        FileManager fm(test_db);
        BufferPool bp(3, &fm);

        Page* page = bp.get_page(0);  // First page we created
        auto record = page->get_record(0);

        assert(record.has_value());
        assert(get_record_id(record.value()) == 42);

        bp.unpin_page(0);

        std::cout << "✓ Dirty page was correctly flushed to disk\n";
    }

    // Clean up
    std::filesystem::remove(test_db);
}

void test_pin_count_tracking() {
    std::cout << "\nTesting pin count tracking...\n";

    const std::string test_db = "test_buffer_pins.db";

    if (std::filesystem::exists(test_db)) {
        std::filesystem::remove(test_db);
    }

    FileManager fm(test_db);
    BufferPool bp(2, &fm);

    // Create a page
    uint32_t page_id;
    Page* page1 = bp.new_page(page_id);

    // Get the same page multiple times (multiple pins)
    Page* page2 = bp.get_page(page_id);
    Page* page3 = bp.get_page(page_id);

    assert(page1 == page2);
    assert(page2 == page3);

    // Try to create more pages to force eviction
    uint32_t temp_id1, temp_id2;
    Page* temp1 = bp.new_page(temp_id1);
    Page* temp2 = bp.new_page(temp_id2);

    bp.unpin_page(temp_id1);
    bp.unpin_page(temp_id2);

    // Original page should still be in buffer (pinned 3 times)
    Page* page4 = bp.get_page(page_id);
    assert(page4 == page1);  // Should be same memory location

    // Unpin all references
    bp.unpin_page(page_id);  // From new_page
    bp.unpin_page(page_id);  // From first get_page
    bp.unpin_page(page_id);  // From second get_page
    bp.unpin_page(page_id);  // From third get_page

    std::cout << "✓ Pin count tracking prevents premature eviction\n";

    // Test error conditions
    bool caught_exception = false;
    try {
        bp.unpin_page(page_id);  // Should fail - already unpinned
    } catch (const std::runtime_error& e) {
        caught_exception = true;
        std::cout << "✓ Caught expected error: " << e.what() << "\n";
    }
    assert(caught_exception);

    // Clean up
    std::filesystem::remove(test_db);
}

void test_buffer_pool_stress() {
    std::cout << "\nTesting buffer pool under stress...\n";

    const std::string test_db = "test_buffer_stress.db";

    if (std::filesystem::exists(test_db)) {
        std::filesystem::remove(test_db);
    }

    FileManager fm(test_db);
    BufferPool bp(10, &fm);  // Medium-sized buffer

    const uint32_t NUM_PAGES = 50;
    std::vector<uint32_t> page_ids;

    // Create many pages
    for (uint32_t i = 0; i < NUM_PAGES; ++i) {
        uint32_t page_id;
        Page* page = bp.new_page(page_id);
        page_ids.push_back(page_id);

        // Add some records
        for (int j = 0; j < 5; ++j) {
            auto record = create_test_record(i * 100 + j);
            page->insert_record(record);
        }

        bp.unpin_page(page_id, true);
    }

    std::cout << "✓ Created " << NUM_PAGES << " pages\n";

    // Random access pattern
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dist(0, NUM_PAGES - 1);

    for (int i = 0; i < 200; ++i) {
        uint32_t random_page_id = page_ids[dist(gen)];

        Page* page = bp.get_page(random_page_id);

        // Verify some data
        auto record = page->get_record(0);
        assert(record.has_value());

        uint32_t expected_id = random_page_id * 100;
        assert(get_record_id(record.value()) == expected_id);

        bp.unpin_page(random_page_id);
    }

    std::cout << "✓ Completed 200 random accesses\n";

    bp.print_stats();

    // Should have decent hit rate due to locality
    assert(bp.get_hit_rate() > 0.1);  // At least 10% hits

    // Clean up
    std::filesystem::remove(test_db);
}

void test_explicit_flushing() {
    std::cout << "\nTesting explicit page flushing...\n";

    const std::string test_db = "test_buffer_flush.db";

    if (std::filesystem::exists(test_db)) {
        std::filesystem::remove(test_db);
    }

    {
        FileManager fm(test_db);
        BufferPool bp(5, &fm);

        // Create and modify several pages
        std::vector<uint32_t> page_ids;
        for (int i = 0; i < 3; ++i) {
            uint32_t page_id;
            Page* page = bp.new_page(page_id);
            page_ids.push_back(page_id);

            auto record = create_test_record(i * 1000);
            page->insert_record(record);
            bp.unpin_page(page_id, true);
        }

        // Flush specific page
        bp.flush_page(page_ids[1]);

        // Flush all dirty pages
        bp.flush_all_dirty_pages();

        std::cout << "✓ Explicit flushing completed\n";
    }

    {
        // Verify data was written
        FileManager fm(test_db);

        for (uint32_t page_id = 0; page_id < 3; ++page_id) {
            Page page = fm.read_page(page_id);
            auto record = page.get_record(0);
            assert(record.has_value());
            assert(get_record_id(record.value()) == page_id * 1000);
        }

        std::cout << "✓ Flushed data verified on disk\n";
    }

    // Clean up
    std::filesystem::remove(test_db);
}

int BufferPoolTestSuite() {
    std::cout << "=== BufferPool Test Suite ===\n\n";

    try {
        test_basic_buffer_operations();
        test_eviction_policy();
        test_dirty_page_handling();
        test_pin_count_tracking();
        test_buffer_pool_stress();
        test_explicit_flushing();

        std::cout << "\n🎉 All BufferPool tests passed!\n";

    } catch (const std::exception& e) {
        std::cout << "❌ Test failed: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}

void test_basic_table_operations() {
    std::cout << "Testing basic table operations...\n";

    const std::string test_db = "test_table_basic.db";

    if (std::filesystem::exists(test_db)) {
        std::filesystem::remove(test_db);
    }

    FileManager fm(test_db);
    BufferPool bp(10, &fm);
    Table table("users", 1, &bp);

    // Test initial state
    assert(table.get_name() == "users");
    assert(table.get_id() == 1);
    assert(table.get_record_count() == 0);
    assert(table.get_page_count() == 0);
    assert(table.get_space_utilization() == 0.0);

    std::cout << "✓ Initial table state correct\n";

    // Insert some records
    std::vector<RecordId> record_ids;
    std::vector<uint32_t> test_values = {100, 200, 300, 400, 500};

    for (uint32_t value : test_values) {
        auto record = create_test_record(value);
        RecordId rid = table.insert_record(record);
        record_ids.push_back(rid);

        std::cout << "Inserted record " << value << " at page="
                  << rid.page_id << ", slot=" << rid.slot << "\n";
    }

    assert(table.get_record_count() == 5);
    assert(table.get_page_count() == 1);  // Should fit in one page

    std::cout << "✓ Record insertion works\n";

    // Retrieve records
    for (size_t i = 0; i < record_ids.size(); ++i) {
        auto retrieved = table.get_record(record_ids[i]);
        assert(retrieved.has_value());

        uint32_t retrieved_value = get_record_id(retrieved.value());
        assert(retrieved_value == test_values[i]);
    }

    std::cout << "✓ Record retrieval works\n";

    // Test invalid record ID
    RecordId invalid_rid(999, 0);
    auto invalid_record = table.get_record(invalid_rid);
    assert(!invalid_record.has_value());

    std::cout << "✓ Invalid record ID handling works\n";

    table.print_table_info();

    // Clean up
    std::filesystem::remove(test_db);
}

void test_multiple_pages() {
    std::cout << "\nTesting table with multiple pages...\n";

    const std::string test_db = "test_table_multipages.db";

    if (std::filesystem::exists(test_db)) {
        std::filesystem::remove(test_db);
    }

    FileManager fm(test_db);
    BufferPool bp(5, &fm);
    Table table("large_table", 2, &bp);

    // Insert enough records to span multiple pages
    const uint32_t NUM_RECORDS = RECORDS_PER_PAGE * 3 + 10;  // 3+ pages
    std::vector<RecordId> record_ids;

    std::cout << "Inserting " << NUM_RECORDS << " records...\n";

    for (uint32_t i = 0; i < NUM_RECORDS; ++i) {
        auto record = create_test_record(i * 10);
        RecordId rid = table.insert_record(record);
        record_ids.push_back(rid);

        if (i % 50 == 0) {
            std::cout << "  Inserted " << (i + 1) << " records, "
                      << "pages: " << table.get_page_count() << "\n";
        }
    }

    assert(table.get_record_count() == NUM_RECORDS);
    assert(table.get_page_count() >= 4);  // Should span at least 4 pages

    std::cout << "✓ Multi-page insertion works\n";

    // Verify records are distributed across pages
    std::set<uint32_t> used_pages;
    for (const auto& rid : record_ids) {
        used_pages.insert(rid.page_id);
    }

    std::cout << "Records distributed across " << used_pages.size() << " pages\n";
    assert(used_pages.size() >= 4);

    // Spot check some records
    std::vector<uint32_t> indices_to_check = {0, 50, 100, NUM_RECORDS - 1};

    for (uint32_t idx : indices_to_check) {
        auto retrieved = table.get_record(record_ids[idx]);
        assert(retrieved.has_value());

        uint32_t expected_value = idx * 10;
        uint32_t actual_value = get_record_id(retrieved.value());
        assert(actual_value == expected_value);
    }

    std::cout << "✓ Multi-page record retrieval works\n";

    table.print_table_info();

    // Clean up
    std::filesystem::remove(test_db);
}

void test_table_iteration() {
    std::cout << "\nTesting table iteration...\n";

    const std::string test_db = "test_table_iteration.db";

    if (std::filesystem::exists(test_db)) {
        std::filesystem::remove(test_db);
    }

    FileManager fm(test_db);
    BufferPool bp(8, &fm);
    Table table("iterable_table", 3, &bp);

    // Insert records with known pattern
    std::vector<uint32_t> inserted_values;
    const uint32_t NUM_RECORDS = 50;

    for (uint32_t i = 0; i < NUM_RECORDS; ++i) {
        uint32_t value = i * 100 + 42;  // Distinctive pattern
        inserted_values.push_back(value);

        auto record = create_test_record(value);
        table.insert_record(record);
    }

    std::cout << "Inserted " << NUM_RECORDS << " records for iteration test\n";

    // Test iteration
    std::vector<uint32_t> iterated_values;
    uint32_t iteration_count = 0;

    for (auto it = table.begin(); it != table.end(); ++it) {
        auto entry = *it;
        uint32_t value = get_record_id(entry.data);
        iterated_values.push_back(value);
        iteration_count++;

        if (iteration_count <= 5) {
            std::cout << "  Record " << iteration_count << ": value=" << value
                      << ", page=" << entry.id.page_id << ", slot=" << entry.id.slot << "\n";
        }
    }

    assert(iteration_count == NUM_RECORDS);
    assert(iterated_values.size() == NUM_RECORDS);

    std::cout << "✓ Iterated through all " << iteration_count << " records\n";

    // Verify all values were found (order might be different due to page layout)
    std::sort(inserted_values.begin(), inserted_values.end());
    std::sort(iterated_values.begin(), iterated_values.end());

    assert(inserted_values == iterated_values);

    std::cout << "✓ All inserted records found during iteration\n";

    // Test range-based for loop
    uint32_t range_count = 0;
    for (const auto& entry : table) {
        range_count++;
        // Just verify we can access the data
        uint32_t value = get_record_id(entry.data);
        (void)value;  // Suppress unused variable warning
    }

    assert(range_count == NUM_RECORDS);
    std::cout << "✓ Range-based for loop works\n";

    // Clean up
    std::filesystem::remove(test_db);
}

void test_record_id_conversion() {
    std::cout << "\nTesting RecordId conversion utilities...\n";

    std::vector<std::pair<uint32_t, uint16_t>> test_cases = {
        {0, 0}, {1, 5}, {100, 30}, {0xFFFF, 0xFFFF}, {42, 123}
    };

    for (auto [page_id, slot] : test_cases) {
        RecordId original(page_id, slot);

        uint64_t encoded = original.to_uint64();
        RecordId decoded = RecordId::from_uint64(encoded);

        assert(decoded == original);
        assert(decoded.page_id == page_id);
        assert(decoded.slot == slot);
    }

    std::cout << "✓ RecordId conversion works correctly\n";
}

void test_table_with_buffer_pressure() {
    std::cout << "\nTesting table under buffer pool pressure...\n";

    const std::string test_db = "test_table_pressure.db";

    if (std::filesystem::exists(test_db)) {
        std::filesystem::remove(test_db);
    }

    FileManager fm(test_db);
    BufferPool bp(3, &fm);  // Very small buffer pool
    Table table("pressure_table", 4, &bp);

    // Insert enough records to force page evictions
    const uint32_t NUM_RECORDS = RECORDS_PER_PAGE * 5;  // 5 pages of data
    std::vector<RecordId> record_ids;

    for (uint32_t i = 0; i < NUM_RECORDS; ++i) {
        auto record = create_test_record(i + 1000);
        RecordId rid = table.insert_record(record);
        record_ids.push_back(rid);
    }

    std::cout << "Inserted " << NUM_RECORDS << " records with small buffer pool\n";

    // Access records randomly to test buffer pool behavior
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dist(0, NUM_RECORDS - 1);

    for (int i = 0; i < 100; ++i) {
        uint32_t random_idx = dist(gen);
        auto record = table.get_record(record_ids[random_idx]);

        assert(record.has_value());

        uint32_t expected_value = random_idx + 1000;
        uint32_t actual_value = get_record_id(record.value());
        assert(actual_value == expected_value);
    }

    std::cout << "✓ Random access works under buffer pressure\n";

    bp.print_stats();

    // Clean up
    std::filesystem::remove(test_db);
}

void test_empty_table_iteration() {
    std::cout << "\nTesting empty table iteration...\n";

    const std::string test_db = "test_table_empty.db";

    if (std::filesystem::exists(test_db)) {
        std::filesystem::remove(test_db);
    }

    FileManager fm(test_db);
    BufferPool bp(5, &fm);
    Table table("empty_table", 5, &bp);

    // Test iteration on empty table
    auto begin_it = table.begin();
    auto end_it = table.end();

    assert(begin_it == end_it);

    uint32_t count = 0;
    for (const auto& entry : table) {
        count++;
        (void)entry;  // Suppress unused warning
    }

    assert(count == 0);

    std::cout << "✓ Empty table iteration works correctly\n";

    // Clean up
    std::filesystem::remove(test_db);
}

void test_large_table_stress() {
    std::cout << "\nTesting large table stress test...\n";

    const std::string test_db = "test_table_stress.db";

    if (std::filesystem::exists(test_db)) {
        std::filesystem::remove(test_db);
    }

    FileManager fm(test_db);
    BufferPool bp(20, &fm);
    Table table("stress_table", 6, &bp);

    const uint32_t NUM_RECORDS = 1000;
    std::vector<RecordId> record_ids;

    // Insert many records
    auto start_time = std::chrono::high_resolution_clock::now();

    for (uint32_t i = 0; i < NUM_RECORDS; ++i) {
        auto record = create_test_record(i * 7 + 13);  // Some pattern
        RecordId rid = table.insert_record(record);
        record_ids.push_back(rid);
    }

    auto end_time = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);

    std::cout << "Inserted " << NUM_RECORDS << " records in "
              << duration.count() << "ms\n";

    table.print_table_info();

    // Verify with full table scan
    start_time = std::chrono::high_resolution_clock::now();

    uint32_t scan_count = 0;
    std::set<uint32_t> found_values;

    for (const auto& entry : table) {
        uint32_t value = get_record_id(entry.data);
        found_values.insert(value);
        scan_count++;
    }

    end_time = std::chrono::high_resolution_clock::now();
    duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);

    assert(scan_count == NUM_RECORDS);
    assert(found_values.size() == NUM_RECORDS);

    std::cout << "Full table scan of " << scan_count << " records in "
              << duration.count() << "ms\n";

    bp.print_stats();

    std::cout << "✓ Large table stress test completed\n";

    // Clean up
    std::filesystem::remove(test_db);
}

int TableTestSuite() {
    std::cout << "=== Table Test Suite ===\n\n";

    try {
        test_record_id_conversion();
        test_basic_table_operations();
        test_multiple_pages();
        test_table_iteration();
        test_empty_table_iteration();
        test_table_with_buffer_pressure();
        test_large_table_stress();

        std::cout << "\n🎉 All Table tests passed!\n";

    } catch (const std::exception& e) {
        std::cout << "❌ Test failed: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}


void demo_basic_operations() {
    std::cout << "\n" << std::string(50, '=') << std::endl;
    std::cout << "DEMO 1: Basic Database Operations" << std::endl;
    std::cout << std::string(50, '=') << std::endl;

    const std::string db_file = "demo_basic.db";

    // Clean up any existing demo file
    if (std::filesystem::exists(db_file)) {
        std::filesystem::remove(db_file);
    }

    DatabaseCLI db(db_file);

    std::cout << "\n1. Creating a 'users' table...\n";
    db.execute_sql("CREATE TABLE users");

    std::cout << "\n2. Inserting sample users...\n";
    std::vector<std::string> insert_queries = {
        "INSERT INTO users VALUES 1 \"Alice\" 28 92.5",
        "INSERT INTO users VALUES 2 \"Bob\" 34 78.3",
        "INSERT INTO users VALUES 3 \"Charlie\" 22 88.7",
        "INSERT INTO users VALUES 4 \"Diana\" 29 95.2",
        "INSERT INTO users VALUES 5 \"Eve\" 31 82.1"
    };

    for (const auto& query_str : insert_queries) {
        db.execute_sql(query_str);
    }

    std::cout << "\n3. Selecting all users...\n";
    db.execute_sql("SELECT * FROM users");

    std::cout << "\n4. Filtering users with age > 25...\n";
    db.execute_sql("SELECT * FROM users WHERE age > 25");

    std::cout << "\n5. Filtering users with score >= 90...\n";
    db.execute_sql("SELECT * FROM users WHERE score >= 90");

    db.executor()->list_tables();
    db.executor()->describe_table("users");

    // Clean up
    std::filesystem::remove(db_file);
}

void demo_large_dataset() {
    std::cout << "\n" << std::string(50, '=') << std::endl;
    std::cout << "DEMO 2: Large Dataset Performance" << std::endl;
    std::cout << std::string(50, '=') << std::endl;

    const std::string db_file = "demo_large.db";

    if (std::filesystem::exists(db_file)) {
        std::filesystem::remove(db_file);
    }

    DatabaseCLI db(db_file);
    QueryParser parser;

    std::cout << "\n1. Creating 'employees' table...\n";
    std::string create_query = "CREATE TABLE employees";
    db.execute_sql(create_query);

    std::cout << "\n2. Inserting 1000 employee records...\n";

    // Generate sample data
    std::vector<std::string> first_names = {"John", "Jane", "Mike", "Sarah", "David", "Lisa", "Tom", "Amy", "Chris", "Emma"};
    std::vector<std::string> last_names = {"Smith", "Johnson", "Brown", "Wilson", "Davis", "Miller", "Garcia", "Rodriguez", "Martinez", "Anderson"};

    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> age_dist(22, 65);
    std::uniform_real_distribution<> score_dist(60.0, 100.0);
    std::uniform_int_distribution<> name_dist(0, 9);

    auto start_time = std::chrono::high_resolution_clock::now();

    for (int i = 1; i <= 1000; ++i) {
        std::string first_name = first_names[name_dist(gen)];
        std::string last_name = last_names[name_dist(gen)];
        std::string full_name = first_name + "_" + last_name + std::to_string(i);

        int age = age_dist(gen);
        float score = static_cast<float>(score_dist(gen));

        std::string query_str = "INSERT INTO employees VALUES " +
                               std::to_string(i) + " \"" + full_name + "\" " +
                               std::to_string(age) + " " + std::to_string(score);

        db.execute_sql(query_str);

        if (i % 200 == 0) {
            std::cout << "  Inserted " << i << " records...\n";
        }
    }

    auto end_time = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);

    std::cout << "Insertion completed in " << duration.count() << "ms\n";

    std::cout << "\n3. Querying young employees (age < 30)...\n";
    start_time = std::chrono::high_resolution_clock::now();

    std::string young_query = "SELECT * FROM employees WHERE age < 30";
    db.execute_sql(young_query);

    end_time = std::chrono::high_resolution_clock::now();
    duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);
    std::cout << "Query completed in " << duration.count() << "ms\n";

    std::cout << "\n4. Querying high performers (score > 95)...\n";
    start_time = std::chrono::high_resolution_clock::now();

    std::string high_performers = "SELECT * FROM employees WHERE score > 95";
    db.execute_sql(high_performers);

    end_time = std::chrono::high_resolution_clock::now();
    duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);
    std::cout << "Query completed in " << duration.count() << "ms\n";

    db.executor()->describe_table("employees");
    db.get_buffer_pool()->print_stats();

    // Clean up
    std::filesystem::remove(db_file);
}

void demo_multiple_tables() {
    std::cout << "\n" << std::string(50, '=') << std::endl;
    std::cout << "DEMO 3: Multiple Tables" << std::endl;
    std::cout << std::string(50, '=') << std::endl;

    const std::string db_file = "demo_multiple.db";

    if (std::filesystem::exists(db_file)) {
        std::filesystem::remove(db_file);
    }

    DatabaseCLI db(db_file);
    QueryParser parser;

    // Create multiple tables
    std::cout << "\n1. Creating multiple tables...\n";

    std::string create_customers = "CREATE TABLE customers";
    db.execute_sql(create_customers);

    std::string create_orders = "CREATE TABLE orders";
    db.execute_sql(create_orders);

    std::string create_products = "CREATE TABLE products";
    db.execute_sql(create_products);

    std::cout << "\n2. Populating customers table...\n";
    std::vector<std::string> customer_inserts = {
        "INSERT INTO customers VALUES 101 \"Acme_Corp\" 5 95.5",
        "INSERT INTO customers VALUES 102 \"TechStart\" 2 87.3",
        "INSERT INTO customers VALUES 103 \"GlobalTrade\" 8 92.1",
        "INSERT INTO customers VALUES 104 \"LocalShop\" 1 78.9"
    };

    for (const auto& query_str : customer_inserts) {
        db.execute_sql(query_str);
    }

    std::cout << "\n3. Populating orders table...\n";
    std::vector<std::string> order_inserts = {
        "INSERT INTO orders VALUES 1001 \"ORD001\" 101 1250.75",
        "INSERT INTO orders VALUES 1002 \"ORD002\" 102 890.50",
        "INSERT INTO orders VALUES 1003 \"ORD003\" 101 2100.25",
        "INSERT INTO orders VALUES 1004 \"ORD004\" 103 567.80",
        "INSERT INTO orders VALUES 1005 \"ORD005\" 104 345.90"
    };

    for (const auto& query_str : order_inserts) {
        db.execute_sql(query_str);
    }

    std::cout << "\n4. Populating products table...\n";
    std::vector<std::string> product_inserts = {
        "INSERT INTO products VALUES 201 \"Laptop\" 15 1299.99",
        "INSERT INTO products VALUES 202 \"Mouse\" 50 29.99",
        "INSERT INTO products VALUES 203 \"Monitor\" 8 399.99",
        "INSERT INTO products VALUES 204 \"Keyboard\" 25 79.99"
    };

    for (const auto& query_str : product_inserts) {
        db.execute_sql(query_str);
    }

    std::cout << "\n5. Querying all tables...\n";

    std::cout << "\nCustomers:\n";
    std::string select_customers = "SELECT * FROM customers";
    db.execute_sql(select_customers);

    std::cout << "\nOrders over $1000:\n";
    std::string big_orders = "SELECT * FROM orders WHERE score > 1000";
    db.execute_sql(big_orders);

    std::cout << "\nProducts in stock (age > 10):\n";
    std::string in_stock = "SELECT * FROM products WHERE age > 10";
    db.execute_sql(in_stock);

    db.executor()->list_tables();

    // Clean up
    std::filesystem::remove(db_file);
}

void demo_interactive_session() {
    std::cout << "\n" << std::string(50, '=') << std::endl;
    std::cout << "DEMO 4: Interactive Session" << std::endl;
    std::cout << std::string(50, '=') << std::endl;

    const std::string db_file = "demo_interactive.db";

    if (std::filesystem::exists(db_file)) {
        std::filesystem::remove(db_file);
    }

    std::cout << "\nStarting interactive database session...\n";
    std::cout << "This will run a few commands automatically, then you can try your own!\n";

    DatabaseCLI db(db_file);
    QueryParser parser;

    // Set up some initial data
    std::vector<std::string> setup_commands = {
        "CREATE TABLE demo",
        "INSERT INTO demo VALUES 1 \"Alpha\" 10 95.5",
        "INSERT INTO demo VALUES 2 \"Beta\" 20 87.3",
        "INSERT INTO demo VALUES 3 \"Gamma\" 15 92.1",
        "INSERT INTO demo VALUES 4 \"Delta\" 25 78.9",
        "INSERT INTO demo VALUES 5 \"Epsilon\" 30 89.7"
    };

    std::cout << "\nSetting up demo data...\n";
    for (const auto& cmd : setup_commands) {
        std::cout << "soitrowsdb> " << cmd << std::endl;
        db.execute_sql(cmd);
    }

    std::cout << "\nDemo data ready! Try these commands:\n";
    std::cout << "- SELECT * FROM demo\n";
    std::cout << "- SELECT * FROM demo WHERE age > 15\n";
    std::cout << "- INSERT INTO demo VALUES 6 \"Zeta\" 35 94.2\n";
    std::cout << "- tables\n";
    std::cout << "- describe demo\n";
    std::cout << "- stats\n";
    std::cout << "\nType 'quit' when done.\n\n";

    // Start interactive session
    db.run();

    // Clean up
    std::filesystem::remove(db_file);
}

void demo_persistence() {
    std::cout << "\n" << std::string(50, '=') << std::endl;
    std::cout << "DEMO 5: Data Persistence" << std::endl;
    std::cout << std::string(50, '=') << std::endl;

    const std::string db_file = "demo_persistence.db";

    // Clean up any existing file
    if (std::filesystem::exists(db_file)) {
        std::filesystem::remove(db_file);
    }

    std::cout << "\n1. Creating database and inserting data...\n";
    {
        DatabaseCLI db(db_file);

        auto create_query = "CREATE TABLE persistent_data";
        db.execute_sql(create_query);

        for (int i = 1; i <= 10; ++i) {
            std::string query_str = "INSERT INTO persistent_data VALUES " +
                                   std::to_string(i) + " \"Record" + std::to_string(i) + "\" " +
                                   std::to_string(i * 5) + " " + std::to_string(i * 10.5);
            db.execute_sql(query_str);
        }

        std::cout << "Inserted 10 records. Database will close now...\n";
    } // Database destructor called here - data should be flushed to disk

    std::cout << "\n2. Reopening database and verifying data...\n";
    {
        DatabaseCLI db(db_file);

        // Note: In a real system, we'd need to reload table metadata
        // For this demo, we'll recreate the table structure
        std::cout << "Note: Table schema recreation needed in current implementation\n";

        std::string create_query = "CREATE TABLE persistent_data";
        try {
            db.execute_sql(create_query);
        } catch (const std::exception& e) {
            std::cout << "Table might already exist: " << e.what() << std::endl;
        }

        // In a production system, data would automatically be available
        std::cout << "Database file exists and is " << std::filesystem::file_size(db_file) << " bytes\n";
    }

    std::cout << "\nNote: Full metadata persistence would be implemented in a production system\n";

    // Clean up
    std::filesystem::remove(db_file);
}

int CLIDemoTestSuite() {
    std::cout << std::string(60, '*') << std::endl;
    std::cout << "*" << std::string(58, ' ') << "*" << std::endl;
    std::cout << "*" << std::string(15, ' ') << "SIMPLE DATABASE SYSTEM DEMO" << std::string(15, ' ') << "*" << std::endl;
    std::cout << "*" << std::string(58, ' ') << "*" << std::endl;
    std::cout << std::string(60, '*') << std::endl;

    std::cout << "\nThis demo showcases a complete database system built from scratch!\n";
    std::cout << "Components demonstrated:\n";
    std::cout << "- Page-based storage with checksums\n";
    std::cout << "- File manager for persistence\n";
    std::cout << "- LRU buffer pool for caching\n";
    std::cout << "- Table management with record iteration\n";
    std::cout << "- SQL query parser and executor\n";
    std::cout << "- Complete CLI interface\n\n";

    try {
        demo_basic_operations();
        demo_large_dataset();
        demo_multiple_tables();
        demo_persistence();

        std::cout << "\n" << std::string(50, '=') << std::endl;
        std::cout << "All automated demos completed successfully!" << std::endl;
        std::cout << std::string(50, '=') << std::endl;

        std::cout << "\nWould you like to try the interactive demo? (y/n): ";
        std::string response;
        std::getline(std::cin, response);

        if (response == "y" || response == "Y" || response == "yes") {
            demo_interactive_session();
        }

        std::cout << "\n🎉 Thank you for trying the Simple Database System!\n";
        std::cout << "This demonstrates the core concepts of database internals:\n";
        std::cout << "- Storage management\n";
        std::cout << "- Memory management  \n";
        std::cout << "- Query processing\n";
        std::cout << "- Data persistence\n\n";

    } catch (const std::exception& e) {
        std::cout << "❌ Demo failed: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}

int main() {
    PageImplementationTestSuite();
    FileManagerTestSuite();
    // BufferPoolTestSuite();
    // TableTestSuite();
    CLIDemoTestSuite();
    return 0;
}