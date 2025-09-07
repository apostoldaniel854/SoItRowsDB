#pragma once
#include <string>
#include <vector>
#include "Schema.h"

class QueryParser {
private:
    std::vector<std::string> tokenize(const std::string& query);

    static std::string to_upper(const std::string& str);
    Value parse_value(const std::string& str);

public:
    std::unique_ptr<Query> parse(const std::string& query_str);
};