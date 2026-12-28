#ifndef SEMENTISER_H
#define SEMENTISER_H

#include "../Analyser/init.h"
#include "../Optimizer/optimizer.h"
#include "irgen.h"
#include "codegen.h"

class Sementiser {
private:
    std::vector<std::pair<int, std::string>> err_msg;
    std::vector<Func> functions;
    std::vector<IRFunc> functions_ir;
    Block rootBlock;
    IRGenerator ir;
    CodeGen cg;
public:
    Sementiser() = default;
    ~Sementiser() = default;
    std::vector<std::pair<int, std::string>> check_error(bool gen_code, bool optimize);
    void add_error_message(int line, std::string msg);
    TableSymbol* find_in_block(TableSymbol symbol, Block *block);
    TableSymbol* find_in_blocks(TableSymbol symbol, Block *block);
    Func find_in_functions(std::string function);
    void dfs_block(ASTNode *node, Block *block);
    void dfs_stmt_list(ASTNode *node, Block *block);
    void dfs_stmt(ASTNode *node, Block *block, int add_loop_layer);
    std::string dfs_func(ASTNode *node, Block *block);
    std::string dfs_op(ASTNode *node, Block *block, bool block_error = false);
    std::string dfs_logical_op(ASTNode *node, Block *block);
    std::vector<std::string> dfs_func_rparams(ASTNode *node, Block *block);
};

#endif // SEMENTISER_H
