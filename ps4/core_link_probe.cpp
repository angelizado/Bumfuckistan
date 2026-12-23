#include <skate3/joint_solver.hpp>
#include <skate3/assets/big_archive.hpp>
#include <skate3/assets/rx2_world.hpp>
#include "game_data_root.hpp"

#include <cstdio>
#include <exception>

namespace {
FILE* log_file = nullptr;

void log_line(const char* message) {
    std::printf("%s\n", message);
    if (log_file != nullptr) {
        std::fprintf(log_file, "%s\n", message);
        std::fflush(log_file);
    }
}
}

int main() {
    log_file = std::fopen("/data/bumfuckistan-core-link-probe.log", "a");
    log_line("BOOT app=Bumfuckistan_PS4_Core_Link_Probe version=0.3.0");
    try {
        const auto root = skate3::ps4::configure_game_files_root("/data/bumfuckistan-game-root.txt");
        if (root) {
            const auto db_path = skate3::game_files::prepared_file("game/data/big/db.big");
            const bool retail_read = skate3::ps4::can_read_one_byte(skate3::game_files::default_xex()) &&
                                     skate3::ps4::can_read_one_byte(skate3::game_files::default_xexp()) &&
                                     skate3::ps4::can_read_one_byte(db_path);
            log_line("GAME_FILES_ROOT_READY");
            if (retail_read) {
                log_line("RETAIL_READ_PASS default.xex default.xexp db.big");
                try {
                    const skate3::assets::BigArchive archive(db_path);
                    char message[128]{};
                    std::snprintf(message, sizeof(message), "BIG_INDEX_PASS entries=%zu", archive.entries().size());
                    log_line(message);
                    skate3::assets::WorldArchive world(skate3::game_files::data_dir(), "University");
                    const auto& table = world.table("Pres");
                    const auto cells = world.cells("Pres");
                    const auto assets = world.load_cell("cPres_-350_-1050_high");
                    std::size_t meshes = 0;
                    std::size_t textures = 0;
                    for (const auto& asset : assets) {
                        const auto arena = skate3::assets::parse_rx2(asset.data, asset.cell);
                        meshes += arena.meshes.size();
                        textures += arena.textures.size();
                    }
                    std::snprintf(message, sizeof(message), "WORLD_CELL_PASS cells=%zu atoc=%zu assets=%zu meshes=%zu textures=%zu",
                                  cells.size(), table.records.size(), assets.size(), meshes, textures);
                    log_line(message);
                } catch (const std::exception& error) {
                    char message[192]{};
                    std::snprintf(message, sizeof(message), "ASSET_PARSE_FAIL %.160s", error.what());
                    log_line(message);
                }
            } else {
                log_line("RETAIL_READ_FAIL expected_files");
            }
        } else {
            log_line("GAME_FILES_ROOT_MISSING config=/data/bumfuckistan-game-root.txt");
        }
        using namespace skate3::research;
        JointWords joint{};
        ReactionWords reaction_a{};
        ReactionWords reaction_b{};
        const JointTrace trace = joint_iteration_candidate(joint, reaction_a, reaction_b, reference_joint_candidate());
        const bool pass = trace.relative_point == VectorWords{} && trace.linear_candidate == VectorWords{} &&
                          trace.angular_candidate == VectorWords{};
        log_line(pass ? "RESULT PASS stage=joint_iteration" : "RESULT FAIL stage=joint_iteration");
        log_line("LIMITATION diagnostic_only=no_renderer_no_gameplay_no_controller_input_no_audio");
        if (log_file != nullptr) std::fclose(log_file);
        return pass ? 0 : 1;
    } catch (...) {
        log_line("RESULT FAIL stage=exception");
        if (log_file != nullptr) std::fclose(log_file);
        return 2;
    }
}
