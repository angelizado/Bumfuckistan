#include <skate3/physics_probe.hpp>

#include <cstdio>
#include <cstdint>
#include <cstring>

namespace {
FILE* log_file = nullptr;

void log_line(const char* message) {
    std::printf("%s\n", message);
    if (log_file != nullptr) {
        std::fprintf(log_file, "%s\n", message);
        std::fflush(log_file);
    }
}

std::uint32_t float_bits(float value) {
    std::uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

float bits_float(std::uint32_t bits) {
    float value;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}
}

int main() {
    log_file = std::fopen("/data/bumfuckistan-ps4.log", "a");
    log_line("BOOT app=Bumfuckistan_PS4_Port_Probe version=0.1.0");
    log_line("STAGE logger_initialized");

    try {
        using namespace skate3::research;
        BodyWords body{};
        ReactionWords reactions{};
        SimulationWords simulation{};
        body[4] = float_bits(10.0f);
        body[8] = float_bits(2.0f);
        body[36] = float_bits(3.0f);
        reactions[0] = float_bits(0.25f);
        simulation[0xA0 / 4] = float_bits(0.5f);

        const PrefixResult result = displacement_prefix(body, reactions, simulation, host_ieee_candidate());
        const float position_x = bits_float(body[4]);
        const float displacement_x = bits_float(result.linear_displacement[0]);
        std::printf("PHYSICS_SMOKE position_x=%.6f displacement_x=%.6f\n", position_x, displacement_x);
        if (log_file != nullptr) {
            std::fprintf(log_file, "PHYSICS_SMOKE position_x=%.6f displacement_x=%.6f\n", position_x, displacement_x);
            std::fflush(log_file);
        }

        if (body[4] != float_bits(12.0f) || result.linear_displacement[0] != float_bits(2.0f)) {
            log_line("RESULT FAIL stage=physics_smoke");
            if (log_file != nullptr) std::fclose(log_file);
            return 1;
        }

        log_line("RESULT PASS stage=physics_smoke");
        log_line("LIMITATION diagnostic_only=no_renderer_no_gameplay_no_controller_input");
        if (log_file != nullptr) std::fclose(log_file);
        return 0;
    } catch (...) {
        log_line("RESULT FAIL stage=exception");
        if (log_file != nullptr) std::fclose(log_file);
        return 2;
    }
}
