#include "QueryParser.h"

std::vector<std::string> QueryParser::tokenize(const std::string& query) {
    std::vector<std::string> tokens;
    std::istringstream iss(query);
    std::string token;
    
    while (iss >> token) {
        // Remove common punctuation
        if (token.back() == ',' || token.back() == ';') {
            token.pop_back();
        }
        tokens.push_back(token);
    }
    
    return tokens;
}

std::string QueryParser::to_upper(const std::string& str) {
    std::string result = str;
    std::ranges::transform(result, result.begin(), ::toupper);
    return result;
}

Value QueryParser::parse_value(const std::string& str) {
    // Try to parse as int
    try {
        return std::stoi(str);
    } catch (...) {}
    
    // Try to parse as float
    try {
        return std::stof(str);
    } catch (...) {}
    
    // Default to string (remove quotes if present)
    std::string result = str;
    if (result.front() == '"' && result.back() == '"') {
        result = result.substr(1, result.length() - 2);
    }
    return result;
}

std::unique_ptr<Query> QueryParser::parse(const std::string& query_str) {
    auto tokens = tokenize(query_str);
    if (tokens.empty()) {
        throw std::runtime_error("Empty query");
    }
    
    std::string command = to_upper(tokens[0]);
    
    if (command == "CREATE") {
        if (tokens.size() < 3 || to_upper(tokens[1]) != "TABLE") {
            throw std::runtime_error("Invalid CREATE TABLE syntax");
        }
        
        auto query = std::make_unique<Query>(QueryType::CREATE_TABLE, tokens[2]);
        return query;
        
    } else if (command == "INSERT") {
        if (tokens.size() < 4 || to_upper(tokens[1]) != "INTO") {
            throw std::runtime_error("Invalid INSERT syntax");
        }
        
        auto query = std::make_unique<Query>(QueryType::INSERT, tokens[2]);
        
        // Find VALUES keyword and parse values
        auto values_it = std::find_if(tokens.begin(), tokens.end(), 
            [](const std::string& token) { return to_upper(token) == "VALUES"; });
        
        if (values_it == tokens.end()) {
            throw std::runtime_error("INSERT missing VALUES clause");
        }
        
        // Parse values after VALUES keyword
        for (auto it = values_it + 1; it != tokens.end(); ++it) {
            query->values.push_back(parse_value(*it));
        }
        
        return query;
        
    } else if (command == "SELECT") {
        if (tokens.size() < 4) {
            throw std::runtime_error("Invalid SELECT syntax");
        }
        
        // Find FROM keyword
        auto from_it = std::find_if(tokens.begin(), tokens.end(),
            [](const std::string& token) { return to_upper(token) == "FROM"; });
        
        if (from_it == tokens.end()) {
            throw std::runtime_error("SELECT missing FROM clause");
        }
        
        std::string table_name = *(from_it + 1);
        auto query = std::make_unique<Query>(QueryType::SELECT, table_name);
        
        // Parse columns (between SELECT and FROM)
        for (auto it = tokens.begin() + 1; it != from_it; ++it) {
            query->columns.push_back(*it);
        }
        
        // Parse WHERE conditions (if present)
        auto where_it = std::find_if(from_it, tokens.end(),
            [](const std::string& token) { return to_upper(token) == "WHERE"; });
        
        if (where_it != tokens.end()) {
            // Simple WHERE field = value parsing
            if (where_it + 3 < tokens.end()) {
                std::string field = *(where_it + 1);
                std::string op = *(where_it + 2);
                Value value = parse_value(*(where_it + 3));
                
                query->where_conditions.emplace_back(field, op, value);
            }
        }
        
        return query;
        
    } else {
        throw std::runtime_error("Unknown command: " + command);
    }
}