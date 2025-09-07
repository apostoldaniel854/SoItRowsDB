#pragma once
#include "QueryExecutor.h"

class DatabaseCLI {
private:
    std::unique_ptr<FileManager> file_manager;
    std::unique_ptr<BufferPool> buffer_pool;
    std::unique_ptr<QueryExecutor> query_executor;
    QueryParser parser;
    
public:
    DatabaseCLI(const std::string& db_filename) {
        file_manager = std::make_unique<FileManager>(db_filename);
        buffer_pool = std::make_unique<BufferPool>(50, file_manager.get());  // 50-page buffer
        query_executor = std::make_unique<QueryExecutor>(buffer_pool.get());
        
        std::cout << "Simple Database initialized with file: " << db_filename << std::endl;
    }

    void execute_sql(const std::string& sql) {
        auto query = parser.parse(sql);
        query_executor->execute(*query);
    }

    
    void run() {
        std::cout << "\nWelcome to SoItRows!\n";
        std::cout << "Type 'help' for available commands, 'quit' to exit.\n\n";
        
        std::string input;
        while (true) {
            std::cout << "simpledb> ";
            std::getline(std::cin, input);
            
            if (input.empty()) continue;
            
            // Handle special commands
            if (input == "quit" || input == "exit") {
                break;
            } else if (input == "help") {
                print_help();
                continue;
            } else if (input == "tables") {
                query_executor->list_tables();
                continue;
            } else if (input.substr(0, 8) == "describe") {
                std::string table_name = input.substr(9);
                query_executor->describe_table(table_name);
                continue;
            } else if (input == "stats") {
                buffer_pool->print_stats();
                continue;
            }
            
            // Parse and execute SQL
            try {
                execute_sql(input);
            } catch (const std::exception& e) {
                std::cout << "Error: " << e.what() << std::endl;
            }
        }
        
        std::cout << "Goodbye!\n";
    }

    const QueryExecutor* executor() const { return query_executor.get(); }
    const BufferPool* get_buffer_pool() const { return buffer_pool.get(); }
    
private:
    void print_help() {
        std::cout << "\nAvailable commands:\n"
                  << "  CREATE TABLE name           - Create a new table\n"
                  << "  INSERT INTO table VALUES .. - Insert record\n"
                  << "  SELECT * FROM table         - Show all records\n"
                  << "  SELECT * FROM table WHERE.. - Filtered select\n"
                  << "  tables                      - List all tables\n"
                  << "  describe <table>            - Show table schema\n"
                  << "  stats                       - Show buffer pool stats\n"
                  << "  help                        - Show this help\n"
                  << "  quit/exit                   - Exit the database\n\n"
                  << "Example:\n"
                  << "  CREATE TABLE users\n"
                  << "  INSERT INTO users VALUES 1 \"Alice\" 25 85.5\n"
                  << "  SELECT * FROM users WHERE age > 20\n\n";
    }
};