#include "frontend/lexer.hpp"
#include "frontend/parser.hpp"
#include "vm/executor.hpp"

#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

std::string read_file(const std::string& path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) {
        throw std::runtime_error("Failed to open file: " + path); 
    }
    std::string content(file.tellg(), '\0');
    file.seekg(0); 
    file.read(content.data(), content.size());
    return content; 
}


int main(int argc, char* argv[]) {
    try {
        bool dump_tokens = false;
        bool dump_ast_flag = false;
        std::string file_path;

        for (int i = 1; i < argc; ++i) {
            std::string_view arg = argv[i];
            if (arg == "--tokens") {
                dump_tokens = true;
            } else if (arg == "--ast") {
                dump_ast_flag = true;
            } else if (file_path.empty()) {
                file_path = std::string(arg);
            } else {
                throw std::invalid_argument("Unexpected argument: " + std::string(arg));
            }
        }

        if (file_path.empty()) {
            throw std::invalid_argument("Input file path is required");
        }
        std::string content = read_file(file_path);

        cppython::Lexer lexer(content);
        auto tokens = lexer.tokenize();

        if (dump_tokens) {
            for (const auto& tok : tokens) {
                std::cout << tok.loc.line << ":" << tok.loc.col << "\t"
                          << cppython::token_kind_name(tok.kind);
                if (tok.kind == cppython::TokenKind::Newline) {
                    std::cout << "\t\\n";
                } else if (!tok.lexeme.empty()) {
                    std::cout << "\t" << tok.lexeme;
                }
                std::cout << "\n";
            }
            return 0;
        }

        cppython::Parser parser(std::move(tokens));
        cppython::Module mod = parser.parse_module();

        if (dump_ast_flag) {
            cppython::dump_ast(mod, std::cout);
            return 0;
        }
        cppython::Executor executor;
        executor.execute(mod);

        std::cout << "File content read successfully. Size: " << content.size() << " bytes.\n";
        std::cout << "Parsed " << mod.body.size() << " top-level statement(s).\n";
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
    return 0;
}