#include <string>
#include <vector>
#include <variant>
#include <memory>
#include <sstream>
#include "Table.h"

// Query types
enum class QueryType {
    CREATE_TABLE,
    INSERT,
    SELECT
};

// Value types for our simple system
using Value = std::variant<int32_t, float, std::string>;

// WHERE clause condition
struct Condition {
    std::string field_name;
    std::string operator_str;  // "=", ">", "<", etc.
    Value value;
    
    Condition(const std::string& field, const std::string& op, const Value& val)
        : field_name(field), operator_str(op), value(val) {}
};

// Parsed query representation
struct Query {
    QueryType type;
    std::string table_name;
    
    // For INSERT
    std::vector<Value> values;
    
    // For SELECT
    std::vector<std::string> columns;  // "*" means all
    std::vector<Condition> where_conditions;
    
    Query(QueryType t, const std::string& table) : type(t), table_name(table) {}
};

// Record schema definition
struct FieldDefinition {
    std::string name;
    std::string type;  // "int", "float", "string"
    size_t offset;     // Byte offset in record
    size_t size;       // Size in bytes
    
    FieldDefinition(const std::string& n, const std::string& t, size_t off, size_t sz)
        : name(n), type(t), offset(off), size(sz) {}
};

class Schema {
private:
    std::vector<FieldDefinition> fields;
    size_t total_size;
    
public:
    Schema() : total_size(0) {}
    
    void add_field(const std::string& name, const std::string& type);
    Value extract_field(const std::array<uint8_t, RECORD_SIZE>& record, const std::string& field_name) const;
    void pack_values(const std::vector<Value>& values, std::array<uint8_t, RECORD_SIZE>& record) const;
    
    const std::vector<FieldDefinition>& get_fields() const { return fields; }
    size_t get_record_size() const { return total_size; }
    
    void print_schema() const;
};