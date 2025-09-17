#include "cli/cli.h"
#include <iostream>
#include <string>
#include <filesystem>

using namespace misql;

int main(int argc, char* argv[]) {
    try {
        std::string db_file = "data/misql.db";

        // 解析命令行参数
        if (argc > 1) {
            db_file = argv[1];
        }

        // 确保data目录存在
        std::filesystem::path db_path(db_file);
        std::filesystem::create_directories(db_path.parent_path());

        // 创建并运行CLI
        CLI cli(db_file);
        cli.Run();

        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << std::endl;
        return 1;
    } catch (...) {
        std::cerr << "Unknown fatal error occurred." << std::endl;
        return 1;
    }
}