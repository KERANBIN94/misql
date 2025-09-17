#include "cli/cli.h"
#include <iostream>
#include <sstream>
#include <filesystem>

namespace misql {

CLI::CLI(const std::string& db_file_path)
    : is_running_(false), db_file_path_(db_file_path) {

    // 初始化组件
    page_manager_ = std::make_unique<PageManager>(db_file_path_);
    buffer_pool_ = std::make_unique<BufferPool>(32, page_manager_.get()); // 32帧缓冲池
    storage_engine_ = std::make_unique<StorageEngine>(buffer_pool_.get());
    catalog_ = std::make_unique<Catalog>(storage_engine_.get(), true); // 启用持久化
    semantic_analyzer_ = std::make_unique<SemanticAnalyzer>(catalog_.get());
    execution_engine_ = std::make_unique<ExecutionEngine>(catalog_.get(), storage_engine_.get());
}

CLI::~CLI() = default;

void CLI::Run() {
    is_running_ = true;
    PrintWelcome();

    std::string input;
    std::string sql_buffer;
    std::cout << "misql> ";

    while (is_running_ && std::getline(std::cin, input)) {
        if (input.empty()) {
            if (sql_buffer.empty()) {
                std::cout << "misql> ";
            } else {
                std::cout << "    -> ";
            }
            continue;
        }

        // 处理特殊命令（只在没有积累SQL时处理）
        if (sql_buffer.empty()) {
            if (input == "quit" || input == "exit" || input == "\\q") {
                break;
            } else if (input == "help" || input == "\\h") {
                PrintHelp();
                std::cout << "misql> ";
                continue;
            } else if (input == "\\d") {
                // 显示所有表
                std::cout << catalog_->ToString() << std::endl;
                std::cout << "misql> ";
                continue;
            } else if (input == "\\s") {
                // 显示缓冲池统计信息
                buffer_pool_->PrintStats();
                std::cout << "misql> ";
                continue;
            } else if (input == "\\reset") {
                // 重置所有数据
                ResetAllData();
                std::cout << "All data has been reset." << std::endl;
                std::cout << "misql> ";
                continue;
            }
        }

        // 积累SQL语句
        if (!sql_buffer.empty()) {
            sql_buffer += " ";
        }
        sql_buffer += input;

        // 检查是否以分号结尾
        std::string trimmed = sql_buffer;
        // 简单的trim空白字符
        size_t start = trimmed.find_first_not_of(" \t\r\n");
        if (start != std::string::npos) {
            size_t end = trimmed.find_last_not_of(" \t\r\n");
            trimmed = trimmed.substr(start, end - start + 1);
        }

        if (!trimmed.empty() && trimmed.back() == ';') {
            // 处理完整的SQL语句
            ProcessSQL(sql_buffer);
            sql_buffer.clear();
            std::cout << "misql> ";
        } else {
            // 继续等待更多输入
            std::cout << "    -> ";
        }
    }

    std::cout << "Goodbye!" << std::endl;
}

bool CLI::ExecuteSQL(const std::string& sql) {
    ProcessSQL(sql);
    return true; // 简化处理
}

void CLI::PrintWelcome() {
    std::cout << "========================================" << std::endl;
    std::cout << "         MiSQL Database System         " << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "Type 'help' for help, 'quit' to exit." << std::endl;
    std::cout << "Special commands:" << std::endl;
    std::cout << "  \\d     - Show all tables" << std::endl;
    std::cout << "  \\s     - Show buffer pool statistics" << std::endl;
    std::cout << "  \\reset - Reset all data" << std::endl;
    std::cout << "  \\h     - Show help" << std::endl;
    std::cout << "  \\q     - Quit" << std::endl;
    std::cout << std::endl;
}

void CLI::PrintHelp() {
    std::cout << "Supported SQL statements:" << std::endl;
    std::cout << "  CREATE TABLE table_name (col1 type1, col2 type2, ...);" << std::endl;
    std::cout << "  INSERT INTO table_name VALUES (val1, val2, ...);" << std::endl;
    std::cout << "  INSERT INTO table_name (col1, col2) VALUES (val1, val2);" << std::endl;
    std::cout << "  SELECT col1, col2 FROM table_name;" << std::endl;
    std::cout << "  SELECT * FROM table_name WHERE condition;" << std::endl;
    std::cout << "  DELETE FROM table_name WHERE condition;" << std::endl;
    std::cout << std::endl;
    std::cout << "Supported data types:" << std::endl;
    std::cout << "  INTEGER, VARCHAR(n), BOOLEAN" << std::endl;
    std::cout << std::endl;
    std::cout << "Examples:" << std::endl;
    std::cout << "  CREATE TABLE users (id INTEGER, name VARCHAR(50), active BOOLEAN);" << std::endl;
    std::cout << "  INSERT INTO users VALUES (1, 'Alice', TRUE);" << std::endl;
    std::cout << "  SELECT id, name FROM users WHERE active = TRUE;" << std::endl;
}

void CLI::PrintError(const std::vector<Error>& errors) {
    for (const auto& error : errors) {
        std::cout << "ERROR: ";
        switch (error.type) {
            case ErrorType::LEXICAL_ERROR:
                std::cout << "Lexical error at line " << error.line << ", column " << error.column << ": ";
                break;
            case ErrorType::SYNTAX_ERROR:
                std::cout << "Syntax error at line " << error.line << ", column " << error.column << ": ";
                break;
            case ErrorType::SEMANTIC_ERROR:
                std::cout << "Semantic error: ";
                break;
            case ErrorType::EXECUTION_ERROR:
                std::cout << "Execution error: ";
                break;
        }
        std::cout << error.message << std::endl;
    }
}

void CLI::ProcessSQL(const std::string& sql) {
    // 词法分析
    Lexer lexer(sql);
    auto tokens = lexer.Tokenize();

    if (!lexer.GetErrors().empty()) {
        PrintError(lexer.GetErrors());
        return;
    }

    // 语法分析
    Parser parser(tokens);
    auto statements = parser.Parse();

    if (!parser.GetErrors().empty()) {
        PrintError(parser.GetErrors());
        return;
    }

    // 语义分析
    semantic_analyzer_->ClearErrors();
    bool semantic_success = semantic_analyzer_->Analyze(statements);

    if (!semantic_success) {
        PrintError(semantic_analyzer_->GetErrors());
        return;
    }

    // 生成执行计划并执行
    for (const auto& stmt : statements) {
        auto plan = plan_generator_.GeneratePlan(stmt.get());
        if (plan) {
            auto result = execution_engine_->Execute(plan.get());
            if (result.success) {
                if (!result.message.empty()) {
                    std::cout << result.message << std::endl;
                }

                // 如果有结果记录（SELECT查询），显示它们
                if (!result.records.empty()) {
                    for (const auto& record : result.records) {
                        std::cout << record.ToString() << std::endl;
                    }
                }
            } else {
                std::cout << "ERROR: " << result.message << std::endl;
            }
        }
    }
}


bool CLI::ExecuteStatement(const Statement* stmt) {
    // 简化的执行逻辑，主要处理CREATE TABLE语句
    if (auto create_stmt = dynamic_cast<const CreateTableStatement*>(stmt)) {
        // CREATE TABLE已经在语义分析阶段执行了
        std::cout << "Table '" << create_stmt->table_name << "' created successfully." << std::endl;
        return true;
    } else if (auto insert_stmt = dynamic_cast<const InsertStatement*>(stmt)) {
        std::cout << "INSERT statement would be executed here." << std::endl;
        return true;
    } else if (auto select_stmt = dynamic_cast<const SelectStatement*>(stmt)) {
        std::cout << "SELECT statement would be executed here." << std::endl;
        return true;
    } else if (auto delete_stmt = dynamic_cast<const DeleteStatement*>(stmt)) {
        std::cout << "DELETE statement would be executed here." << std::endl;
        return true;
    }
    
    return false;
}

void CLI::ResetAllData() {
    // 清空内存中的目录
    catalog_->Clear();

    // 删除所有数据文件
    try {
        if (std::filesystem::exists("data")) {
            std::filesystem::remove_all("data");
        }
    } catch (...) {
        // 忽略删除错误
    }

    // 重新创建组件
    std::filesystem::create_directories("data");

    // 重新初始化存储组件
    page_manager_ = std::make_unique<PageManager>(db_file_path_);
    buffer_pool_ = std::make_unique<BufferPool>(32, page_manager_.get());
    storage_engine_ = std::make_unique<StorageEngine>(buffer_pool_.get());
    catalog_ = std::make_unique<Catalog>(storage_engine_.get(), true);
    semantic_analyzer_ = std::make_unique<SemanticAnalyzer>(catalog_.get());
    execution_engine_ = std::make_unique<ExecutionEngine>(catalog_.get(), storage_engine_.get());
}

} // namespace misql