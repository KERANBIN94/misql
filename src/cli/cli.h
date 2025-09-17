#pragma once

#include "sql/lexer.h"
#include "sql/parser.h"
#include "sql/semantic_analyzer.h"
#include "sql/execution_plan.h"
#include "execution/execution_engine.h"
#include "catalog/catalog.h"
#include "storage/page_manager.h"
#include "storage/buffer_pool.h"
#include "storage/storage_engine.h"
#include <string>
#include <memory>

namespace misql {

class CLI {
private:
    std::unique_ptr<Catalog> catalog_;
    std::unique_ptr<PageManager> page_manager_;
    std::unique_ptr<BufferPool> buffer_pool_;
    std::unique_ptr<StorageEngine> storage_engine_;
    std::unique_ptr<SemanticAnalyzer> semantic_analyzer_;
    std::unique_ptr<ExecutionEngine> execution_engine_;
    ExecutionPlanGenerator plan_generator_;
    
    bool is_running_;
    std::string db_file_path_;
    
    void PrintWelcome();
    void PrintHelp();
    void PrintError(const std::vector<Error>& errors);
    void ProcessSQL(const std::string& sql);
    bool ExecuteStatement(const Statement* stmt);
    void ResetAllData();
    
public:
    explicit CLI(const std::string& db_file_path = "misql.db");
    ~CLI();
    
    void Run();
    void Stop() { is_running_ = false; }
    
    // 执行SQL语句（用于测试）
    bool ExecuteSQL(const std::string& sql);
};

} // namespace misql