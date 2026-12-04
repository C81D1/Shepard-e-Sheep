// A stand-in for kiro-cli, only for tests. It never talks to anything.
// FAKE_KIRO_MODE picks what it does; FAKE_KIRO_LOG (optional) is a file that
// receives the arguments it was started with and the size of what it read on
// standard input, so a test can check how it was called.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <thread>

int main(int argc, char *argv[])
{
    const std::string input((std::istreambuf_iterator<char>(std::cin)), std::istreambuf_iterator<char>());
    const char *modeEnv = std::getenv("FAKE_KIRO_MODE");
    const std::string mode = modeEnv ? modeEnv : "ok";

    if (const char *log = std::getenv("FAKE_KIRO_LOG")) {
        std::ofstream out(log, std::ios::binary | std::ios::trunc);
        for (int i = 1; i < argc; ++i) {
            out << "arg: " << argv[i] << "\n";
        }
        out << "stdin-bytes: " << input.size() << "\n";
        out << "stdin-has-data-marker: " << (input.find("DATA: what eSheep has learned") != std::string::npos) << "\n";
        const char *noColor = std::getenv("NO_COLOR");
        out << "no-color: " << (noColor ? noColor : "") << "\n";
    }

    const std::string rules =
        R"({"version":1,"description":"Suggested by Kiro","rules":[{"name":"PDFs to Documents","extensions":["pdf"],"source":".","destination":"Documents"}]})";

    if (mode == "ok") {
        std::cout << "\x1B[32mHere is what I suggest.\x1B[0m\r\nPDFs in Downloads usually go to Documents.\n\n"
                  << "BEGIN RULES\n```json\n" << rules << "\n```\nEND RULES\n";
        return 0;
    }
    if (mode == "norules") {
        std::cout << "I don't see enough yet.\nBEGIN RULES\n{\"version\":1,\"rules\":[]}\nEND RULES\n";
        return 0;
    }
    if (mode == "badjson") {
        std::cout << "Try this.\nBEGIN RULES\n{not json at all\nEND RULES\n";
        return 0;
    }
    if (mode == "unsafe") { // valid JSON, but the importer must refuse it
        std::cout << "Try this.\nBEGIN RULES\n"
                     R"({"version":1,"rules":[{"name":"x","extensions":["pdf"],"source":".","destination":"../out"}]})"
                     "\nEND RULES\n";
        return 0;
    }
    if (mode == "noblock") {
        std::cout << "I think you should tidy your PDFs.\n";
        return 0;
    }
    if (mode == "cutoff") {
        std::cout << "Here.\nBEGIN RULES\n" << rules << "\n";
        return 0;
    }
    if (mode == "empty") {
        return 0;
    }
    if (mode == "login") {
        std::cerr << "Error: you are not logged in. Please log in with kiro-cli login.\n";
        return 1;
    }
    if (mode == "fail") {
        std::cerr << "something broke inside\nsecond line\n";
        return 3;
    }
    if (mode == "slow") {
        std::this_thread::sleep_for(std::chrono::seconds(30));
        std::cout << "too late\n";
        return 0;
    }
    return 2;
}
