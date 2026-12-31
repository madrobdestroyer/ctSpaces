#define NOMINMAX
#include "../NotesMarkdown.h"
#include "../ClientNotes.h"
#include <iostream>
#include <stdexcept>
static unsigned checks=0;
static void Check(bool condition,const char *label) {
  if(!condition)throw std::runtime_error(label);
  ++checks;std::cout<<"PASS "<<label<<std::endl;
}
namespace markdown_test {
static unsigned groups=0;
#include "NotesMarkdownCoreTests.inl"
#include "NotesMarkdownEdgeCases.inl"
#include "NotesMarkdownCodeBoundaries.inl"
}
int main(int argc, char **argv) {
  try {
    if (argc == 3 && std::string_view(argv[1]) == "--markdown-edge") {
      const std::string_view index = argv[2];
      if (index != "10" && (index.size() != 1 || index[0] < '1' || index[0] > '9'))
        throw std::runtime_error("Expected a Markdown case from 1 to 10");
      markdown_test::Edge(index == "10" ? 10 : static_cast<unsigned>(index[0] - '0'));
      return 0;
    }
    if (argc != 1) throw std::runtime_error("Unknown Markdown test selector");
    markdown_test::Core();
    markdown_test::CodeBoundaries();
    std::cout<<"Markdown core: "<<checks<<" checks; "<<markdown_test::groups<<" groups; 0 failures; windows/input/clipboard/browser=0.\n";return 0;
  }catch(const std::exception &error){std::cerr<<"FAIL: "<<error.what()<<std::endl;return 1;}
}
