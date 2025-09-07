#include "QueryExecutor.h"


void QueryExecutor::execute(const Query& query) {
    try {
        switch (query.type) {
            case QueryType::CREATE_TABLE:
                execute_create_table(query);
                break;
            case QueryType::INSERT:
                execute_insert(query);
                break;
            case QueryType::SELECT:
                execute_select(query);
                break;
            default:
                throw std::runtime_error("Unknown query type");
        }
    } catch (const std::exception& e) {
        std::cout << "Query execution error: " << e.what() << std::endl;
    }
}

void QueryExecutor::execute_create_table(const Query& query) {
    const std::string& table_name = query.table_name;
    
    // Check if table already exists
    if (tables.find(table_name) != tables.end()) {
        throw std::runtime_error("Table '" + table_name + "' already exists");
    }
    
    // For now, create a simple default schema
    // In a real system, this would parse column definitions from the query
    Schema schema;
    schema.add_field("id", "int");
    schema.add_field("name", "string");
    schema.add_field("age", "int");
    schema.add_field("score", "float");
    
    // Create the table
    uint32_t table_id = static_cast<uint32_t>(tables.size() + 1);
    auto table = std::make_unique<Table>(table_name, table_id, buffer_pool);
    
    // Store table and schema
    tables[table_name] = std::move(table);
    table_schemas[table_name] = std::move(schema);
    
    std::cout << "Created table '" << table_name << "'\n";
    table_schemas[table_name].print_schema();
}

void QueryExecutor::execute_insert(const Query& query) {
    const std::string& table_name = query.table_name;
    
    // Find table
    auto table_it = tables.find(table_name);
    if (table_it == tables.end()) {
        throw std::runtime_error("Table '" + table_name + "' does not exist");
    }
    
    // Find schema
    auto schema_it = table_schemas.find(table_name);
    if (schema_it == table_schemas.end()) {
        throw std::runtime_error("Schema for table '" + table_name + "' not found");
    }
    
    Table* table = table_it->second.get();
    const Schema& schema = schema_it->second;
    
    // Validate value count
    if (query.values.size() != schema.get_fields().size()) {
        throw std::runtime_error("Value count (" + std::to_string(query.values.size()) + 
                                ") doesn't match field count (" + std::to_string(schema.get_fields().size()) + ")");
    }
    
    // Pack values into record
    std::array<uint8_t, RECORD_SIZE> record;
    schema.pack_values(query.values, record);
    
    // Insert record
    RecordId record_id = table->insert_record(record);
    
    std::cout << "Inserted record with ID " << record_id.to_uint64() 
              << " (page=" << record_id.page_id << ", slot=" << record_id.slot << ")\n";
}

void QueryExecutor::execute_select(const Query& query) {
    const std::string& table_name = query.table_name;
    
    // Find table and schema
    auto table_it = tables.find(table_name);
    auto schema_it = table_schemas.find(table_name);
    
    if (table_it == tables.end()) {
        throw std::runtime_error("Table '" + table_name + "' does not exist");
    }
    if (schema_it == table_schemas.end()) {
        throw std::runtime_error("Schema for table '" + table_name + "' not found");
    }
    
    Table* table = table_it->second.get();
    const Schema& schema = schema_it->second;
    
    // Print header
    std::cout << "\n=== SELECT FROM " << table_name << " ===\n";
    
    // Print column headers
    if (query.columns.size() == 1 && query.columns[0] == "*") {
        // Print all columns
        for (const auto& field : schema.get_fields()) {
            std::cout << std::setw(12) << field.name;
        }
    } else {
        // Print specified columns
        for (const auto& col : query.columns) {
            std::cout << std::setw(12) << col;
        }
    }
    std::cout << "\n";
    
    // Print separator
    for (size_t i = 0; i < (query.columns.size() == 1 && query.columns[0] == "*" ? 
                           schema.get_fields().size() : query.columns.size()); ++i) {
        std::cout << "------------";
    }
    std::cout << "\n";
    
    // Scan table and apply filters
    uint32_t row_count = 0;
    uint32_t filtered_count = 0;
    
    for (const auto& entry : *table) {
        row_count++;
        
        // Apply WHERE conditions
        bool matches = true;
        for (const auto& condition : query.where_conditions) {
            try {
                Value field_value = schema.extract_field(entry.data, condition.field_name);
                if (!evaluate_condition(condition, field_value)) {
                    matches = false;
                    break;
                }
            } catch (const std::exception& e) {
                std::cout << "Error evaluating condition: " << e.what() << std::endl;
                matches = false;
                break;
            }
        }
        
        if (matches) {
            filtered_count++;
            
            // Print record
            if (query.columns.size() == 1 && query.columns[0] == "*") {
                // Print all fields
                for (const auto& field : schema.get_fields()) {
                    Value value = schema.extract_field(entry.data, field.name);
                    std::cout << std::setw(12);
                    print_value(value);
                }
            } else {
                // Print specified columns
                for (const auto& col : query.columns) {
                    Value value = schema.extract_field(entry.data, col);
                    std::cout << std::setw(12);
                    print_value(value);
                }
            }
            std::cout << "\n";
        }
    }
    
    std::cout << "\n" << filtered_count << " rows returned";
    if (!query.where_conditions.empty()) {
        std::cout << " (filtered from " << row_count << " total rows)";
    }
    std::cout << "\n";
}

bool QueryExecutor::evaluate_condition(const Condition& condition, const Value& field_value) {
    const std::string& op = condition.operator_str;
    const Value& condition_value = condition.value;
    
    // Type-specific comparisons
    if (std::holds_alternative<int32_t>(field_value) && std::holds_alternative<int32_t>(condition_value)) {
        int32_t field_int = std::get<int32_t>(field_value);
        int32_t condition_int = std::get<int32_t>(condition_value);
        
        if (op == "=") return field_int == condition_int;
        if (op == "!=") return field_int != condition_int;
        if (op == ">") return field_int > condition_int;
        if (op == "<") return field_int < condition_int;
        if (op == ">=") return field_int >= condition_int;
        if (op == "<=") return field_int <= condition_int;
        
    } else if (std::holds_alternative<float>(field_value) && std::holds_alternative<float>(condition_value)) {
        float field_float = std::get<float>(field_value);
        float condition_float = std::get<float>(condition_value);
        
        if (op == "=") return std::abs(field_float - condition_float) < 0.0001f;
        if (op == "!=") return std::abs(field_float - condition_float) >= 0.0001f;
        if (op == ">") return field_float > condition_float;
        if (op == "<") return field_float < condition_float;
        if (op == ">=") return field_float >= condition_float;
        if (op == "<=") return field_float <= condition_float;
        
    } else if (std::holds_alternative<std::string>(field_value) && std::holds_alternative<std::string>(condition_value)) {
        const std::string& field_str = std::get<std::string>(field_value);
        const std::string& condition_str = std::get<std::string>(condition_value);
        
        if (op == "=") return field_str == condition_str;
        if (op == "!=") return field_str != condition_str;
        if (op == ">") return field_str > condition_str;
        if (op == "<") return field_str < condition_str;
        if (op == ">=") return field_str >= condition_str;
        if (op == "<=") return field_str <= condition_str;
    }
    
    throw std::runtime_error("Unsupported comparison: " + op + " between different types");
}

void QueryExecutor::print_value(const Value& value) {
    if (std::holds_alternative<int32_t>(value)) {
        std::cout << std::get<int32_t>(value);
    } else if (std::holds_alternative<float>(value)) {
        std::cout << std::fixed << std::setprecision(2) << std::get<float>(value);
    } else if (std::holds_alternative<std::string>(value)) {
        std::cout << std::get<std::string>(value);
    }
}

void QueryExecutor::list_tables() const {
    std::cout << "\n=== Tables ===\n";
    if (tables.empty()) {
        std::cout << "No tables found.\n";
        return;
    }
    
    for (const auto& [name, table] : tables) {
        std::cout << "- " << name << " (" << table->get_record_count() << " records, "
                  << table->get_page_count() << " pages)\n";
    }
}

void QueryExecutor::describe_table(const std::string& table_name) const {
    auto schema_it = table_schemas.find(table_name);
    if (schema_it == table_schemas.end()) {
        std::cout << "Table '" << table_name << "' not found.\n";
        return;
    }
    
    std::cout << "\n=== Table: " << table_name << " ===\n";
    schema_it->second.print_schema();
    
    auto table_it = tables.find(table_name);
    if (table_it != tables.end()) {
        table_it->second->print_table_info();
    }
}
