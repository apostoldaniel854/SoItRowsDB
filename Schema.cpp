#include "Schema.h"

void Schema::add_field(const std::string& name, const std::string& type) {
    size_t field_size;
    
    if (type == "int") {
        field_size = sizeof(int32_t);
    } else if (type == "float") {
        field_size = sizeof(float);
    } else if (type == "string") {
        field_size = 32;  // Fixed-size strings for simplicity
    } else {
        throw std::runtime_error("Unknown field type: " + type);
    }
    
    if (total_size + field_size > RECORD_SIZE) {
        throw std::runtime_error("Record size would exceed maximum");
    }
    
    fields.emplace_back(name, type, total_size, field_size);
    total_size += field_size;
}

Value Schema::extract_field(const std::array<uint8_t, RECORD_SIZE>& record, const std::string& field_name) const {
    for (const auto& field : fields) {
        if (field.name == field_name) {
            const uint8_t* data_ptr = record.data() + field.offset;
            
            if (field.type == "int") {
                int32_t value;
                std::memcpy(&value, data_ptr, sizeof(int32_t));
                return value;
            } else if (field.type == "float") {
                float value;
                std::memcpy(&value, data_ptr, sizeof(float));
                return value;
            } else if (field.type == "string") {
                std::string value(reinterpret_cast<const char*>(data_ptr), field.size);
                // Remove null padding
                size_t null_pos = value.find('\0');
                if (null_pos != std::string::npos) {
                    value.resize(null_pos);
                }
                return value;
            }
        }
    }
    
    throw std::runtime_error("Field not found: " + field_name);
}

void Schema::pack_values(const std::vector<Value>& values, std::array<uint8_t, RECORD_SIZE>& record) const {
    if (values.size() != fields.size()) {
        throw std::runtime_error("Value count doesn't match field count");
    }
    
    record.fill(0);  // Initialize to zeros
    
    for (size_t i = 0; i < fields.size(); ++i) {
        const auto& field = fields[i];
        const auto& value = values[i];
        uint8_t* data_ptr = record.data() + field.offset;
        
        if (field.type == "int") {
            int32_t int_val = std::get<int32_t>(value);
            std::memcpy(data_ptr, &int_val, sizeof(int32_t));
        } else if (field.type == "float") {
            float float_val = std::get<float>(value);
            std::memcpy(data_ptr, &float_val, sizeof(float));
        } else if (field.type == "string") {
            std::string str_val = std::get<std::string>(value);
            size_t copy_len = std::min(str_val.length(), field.size - 1);
            std::memcpy(data_ptr, str_val.c_str(), copy_len);
            data_ptr[copy_len] = '\0';  // Null terminate
        }
    }
}

void Schema::print_schema() const {
    std::cout << "Schema:\n";
    for (const auto& field : fields) {
        std::cout << "  " << field.name << " (" << field.type << ") "
                  << "offset=" << field.offset << ", size=" << field.size << "\n";
    }
    std::cout << "Total record size: " << total_size << " bytes\n";
}