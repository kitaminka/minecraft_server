#include "application.hpp"
#include "config/config.hpp"
#include "logger/logger.hpp"

int main() {
  auto config = config::ServerConfig::load_or_create();
  logger::start_logger(config.get_data().debug_log);

  Application app(config);
  app.start();

  return 0;
}
