#pragma once

#include "QueryParser.h"
#include <map>

class QueryExecutor {
private:
    BufferPool* buffer_pool;
    std::map<std::string, std::unique_ptr<Table>> tables;
    std::map<std::string, Schema> table_schemas;

    // Helper methods
    bool evaluate_condition(const Condition& condition, const Value& field_value);
    void print_value(const Value& value);
    void print_record(const Schema& schema, const std::array<uint8_t, RECORD_SIZE>& record);

public:
    QueryExecutor(BufferPool* bp) : buffer_pool(bp) {}

    // Execute a parsed query
    void execute(const Query& query);

    // Individual query handlers
    void execute_create_table(const Query& query);
    void execute_insert(const Query& query);
    void execute_select(const Query& query);

    // Utility
    void list_tables() const;
    void describe_table(const std::string& table_name) const;

};