#include "app/kubus_app.hpp"

#include <exception>
#include <iostream>

int main() {
    try {
        kubus::KubusApp app;
        app.run();
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "[kubus] Fatal error: " << e.what() << '\n';
        return 1;
    }
}
