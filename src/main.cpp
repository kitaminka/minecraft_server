#include "application.hpp"

#include <cstdint>
#include <string>
#include <iostream>
#include <bitset>

int main() {
  Application app;

  app.start();

  // uint64_t x;
  // std::stringstream ss;
  // ss << std::hex << "aa5a8924223e4848";
  // ss >> x;
  // output it as a signed type
  // std::cout << x << std::endl;
  // std::cout << std::bitset<64>(x) << std::endl;
  // std::cout << std::stoull("ffffffffffffffff", 0, 16) << std::endl;

  return 0;
}
