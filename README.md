# MiSQL - 小型数据库系统

一个用C++实现的简单关系型数据库系统，支持基本的SQL操作。

## 功能特性

### ✅ 已实现功能

#### 1. SQL编译器
- **词法分析器(Lexer)**: 支持SQL关键字、标识符、常量、运算符识别
- **语法分析器(Parser)**: 构建抽象语法树(AST)，支持CREATE TABLE、INSERT、SELECT、DELETE
- **语义分析器**: 表/列存在性检查、类型一致性检查、系统目录维护
- **执行计划生成器**: 将AST转换为逻辑执行计划

#### 2. 存储系统
- **页式存储**: 4KB固定页大小，支持页的分配、释放、读写
- **LRU缓冲池**: 页缓存机制，支持缓存命中统计和替换日志
- **持久化**: 数据存储到磁盘文件，重启后数据不丢失

#### 3. 系统目录
- **表信息管理**: 维护表结构、列信息等元数据
- **目录查询**: 支持表存在性检查、列信息获取

#### 4. CLI接口
- **交互式命令行**: 支持SQL语句输入和执行
- **调试输出**: 显示词法分析、语法分析、语义分析、执行计划的详细信息
- **特殊命令**: `\\d`显示所有表，`\\s`显示缓冲池统计信息

## 编译和运行

### 前提条件
- CMake 3.20+
- C++17兼容编译器 (GCC 7+, Clang 5+, MSVC 2017+)

### 编译步骤

```bash
# 创建构建目录
mkdir build
cd build

# 配置和编译
cmake ..
cmake --build .

# Windows
cmake -G "Unix Makefiles" ..
# Linux
cmake ..

make
```

### 运行

```bash
# 运行主程序
./misql

# 或指定数据库文件
./misql mydatabase.db
```

### 运行测试

```bash
# 运行所有测试
ctest

# 运行特定测试
./test_lexer
./test_parser
./test_storage
```

## 使用示例

### 启动数据库

```
D:\misql\build> .\misql.exe
========================================
         MiSQL Database System         
========================================
Type 'help' for help, 'quit' to exit.
Special commands:
  \d  - Show all tables
  \s  - Show buffer pool statistics
  \h  - Show help
  \q  - Quit

misql>
```

### 创建表

```sql
misql> CREATE TABLE users (id INTEGER, name VARCHAR(50), active BOOLEAN);

Processing SQL: CREATE TABLE users (id INTEGER, name VARCHAR(50), active BOOLEAN);
----------------------------------------
1. Lexical Analysis:
Tokens: [CREATE:CREATE], [TABLE:TABLE], [IDENTIFIER:USERS], ...

2. Syntax Analysis:
AST:
  CREATE TABLE USERS (id:INTEGER, name:VARCHAR(50), active:BOOLEAN)

3. Semantic Analysis:
Semantic analysis passed.

4. Execution Plan:
Tree format:
  CreateTable(table=USERS, columns=[id:INTEGER, name:VARCHAR(50), active:BOOLEAN])

5. Execution:
Table 'USERS' created successfully.
----------------------------------------
```

### 插入数据

```sql
misql> INSERT INTO users VALUES (1, 'Alice', TRUE);
```

### 查询数据

```sql
misql> SELECT id, name FROM users WHERE active = TRUE;
```

### 特殊命令

```sql
misql> \d
Catalog (1 tables):
  Table: USERS (id:INTEGER, name:VARCHAR(50), active:BOOLEAN)

misql> \s
Buffer Pool Statistics:
  Pool Size: 32
  Cache Hits: 0
  Cache Misses: 0
  Hit Ratio: 0%
  Free Frames: 32
```

## 支持的SQL语法

### 数据类型
- `INTEGER`: 32位整数
- `VARCHAR(n)`: 可变长度字符串，最大长度n
- `BOOLEAN`: 布尔值 (TRUE/FALSE)

### CREATE TABLE
```sql
CREATE TABLE table_name (
    column1 datatype,
    column2 datatype,
    ...
);
```

### INSERT
```sql
INSERT INTO table_name VALUES (value1, value2, ...);
INSERT INTO table_name (column1, column2) VALUES (value1, value2);
```

### SELECT
```sql
SELECT column1, column2 FROM table_name;
SELECT * FROM table_name WHERE condition;
```

### DELETE
```sql
DELETE FROM table_name WHERE condition;
```

### 支持的操作符
- 比较: `=`, `!=`, `<>`, `<`, `>`, `<=`, `>=`
- 逻辑: `AND`, `OR`, `NOT`
- 算术: `+`, `-`, `*`, `/`

## 项目结构

```
misql/
├── src/
│   ├── common/          # 公共类型和工具
│   ├── sql/             # SQL编译器
│   │   ├── lexer.cpp/h     # 词法分析器
│   │   ├── parser.cpp/h    # 语法分析器
│   │   ├── ast.cpp/h       # 抽象语法树
│   │   ├── semantic_analyzer.cpp/h  # 语义分析器
│   │   └── execution_plan.cpp/h     # 执行计划生成器
│   ├── storage/         # 存储系统
│   │   ├── page_manager.cpp/h       # 页管理器
│   │   └── buffer_pool.cpp/h        # 缓冲池
│   ├── catalog/         # 系统目录
│   │   ├── catalog.cpp/h            # 目录管理器
│   │   └── table_info.cpp/h         # 表信息
│   ├── cli/             # 命令行接口
│   │   └── cli.cpp/h               # CLI实现
│   └── main.cpp         # 主程序入口
├── tests/               # 测试文件
├── examples/            # 示例SQL文件
├── CMakeLists.txt       # CMake配置
└── README.md           # 项目说明
```

## 开发计划

### 🚧 正在开发
- 执行引擎和物理算子实现
- 存储引擎（记录管理、索引）
- 更完整的SQL支持

### 📋 待开发功能
- JOIN操作支持
- 索引系统（B+树）
- 事务处理
- 并发控制
- 查询优化器
- 更多数据类型（FLOAT、DATE等）
- 约束支持（PRIMARY KEY、FOREIGN KEY等）

## 贡献

欢迎提交Issue和Pull Request来改进这个项目！

## 许可证

MIT License