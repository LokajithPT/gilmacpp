#include <filesystem>
#include <iostream>
#include <iterator>

int main() {
  for (const auto &entry : std::filesystem::recursive_directory_iterator(
           std::filesystem::path("."))) {
    std::cout << entry.path() << std::endl;
  }

  return 0;
}
