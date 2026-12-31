// Mario Party 3: Recompiled on RecompFrontend: its launcher (Load ROM, Start Game), settings menus, input and RT64
// render context, with the picture behind the launcher's menu (lib/mario-party-engine's launcher_background.cpp). A ROM
// given as --rom=<path>, by a launcher that keeps the player's copy (recomplauncher.json), is taken as Load ROM takes
// it (the engine's launcher_rom.cpp). The natives the patches call are recomp_api.cpp, the settings config.cpp.

#include <cstdio>
#include <cstring>
#include <cassert>
#include <algorithm>
#include <vector>
#include <array>
#include <string>
#include <stdexcept>
#include <cinttypes>
#include <filesystem>

#ifndef __EMSCRIPTEN__
#include "nfd.h" // a browser has no native file dialogs; RecompFrontend asks the page instead
#endif

#include "ultramodern/ultra64.h"
#include "ultramodern/ultramodern.hpp"

#define SDL_MAIN_HANDLED
#ifdef _WIN32
#include "SDL.h"
#else
#include "SDL2/SDL.h"
#include "SDL2/SDL_syswm.h"
#undef None
#undef Status
#undef LockMask
#undef ControlMask
#undef Success
#undef Always
#endif

#include "recompui/recompui.h"
#include "recompui/program_config.h"
#include "recompui/renderer.h"
#include "recompui/config.h"
#include "util/file.h"
#ifdef __EMSCRIPTEN__
#include "audio_output.h"
#endif
#include "recompinput/input_events.h"
#include "recompinput/recompinput.h"
#include "recompinput/profiles.h"

#include "marioparty3.h"
#include "librecomp/game.hpp"
#include "librecomp/mods.hpp"
#include "librecomp/helpers.hpp"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <timeapi.h>
#include "SDL_syswm.h"
#endif

#include "icon_bytes.h"
#include "launcher_background_bytes.h"
#include "../../lib/mario-party-engine/src/launcher_background.h"
#include "../../lib/mario-party-engine/src/fast_forward.h"
#include "../../lib/mario-party-engine/src/rewind.h"
#include "../../lib/mario-party-engine/src/launcher_rom.h"
#include "../../lib/mario-party-engine/src/crash_report.h"
#include "../../lib/mario-party-engine/src/netplay/menu.h"
#if defined(__linux__)
#include "window_icon_bmp.h"
#endif

const std::string version_string = "0.2.170";

template<typename... Ts>
void exit_error(const char* str, Ts ...args) {
    ((void)fprintf(stderr, str, args), ...);
    assert(false);
    ultramodern::error_handling::quick_exit(__FILE__, __LINE__, __FUNCTION__);
}

ultramodern::gfx_callbacks_t::gfx_data_t create_gfx() {
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
    SDL_SetHint(SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS4_RUMBLE, "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS5_RUMBLE, "1");
    SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");

    // Emscripten's SDL2 is built without haptics, and asking for them there fails the whole call, gamepads with it.
#ifdef __EMSCRIPTEN__
    const Uint32 sdl_subsystems = SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_JOYSTICK;
#else
    const Uint32 sdl_subsystems = SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_JOYSTICK | SDL_INIT_HAPTIC;
#endif
    if (SDL_Init(sdl_subsystems) < 0) {
        exit_error("Failed to initialize SDL2: %s\n", SDL_GetError());
    }

    fprintf(stdout, "SDL Video Driver: %s\n", SDL_GetCurrentVideoDriver());
    return {};
}

// A port has a controller when its player is assigned, or until players are assigned when it is port 1 or a connected
// pad's (RECOMPINPUT_PADS_IN_ORDER: the second pad connected plays port 2, and so on), as a console has a controller
// in each port a pad is plugged into: the game offers players for those ports alone. Each has a Rumble Pak in it, which
// the game starts with osMotorInit and shakes with __osMotorAccess (the runtime's, to that port's pad): with no pak the
// runtime's osMotorInit answers PFS_ERR_NOPACK and the game never rumbles.
ultramodern::input::connected_device_info_t get_connected_device_info(int controller_num) {
    bool unassigned = recompinput::players::get_number_of_assigned_players() == 0;
    if ((unassigned && (controller_num == 0 || (size_t)controller_num < recompinput::get_detected_controller_count())) ||
        recompinput::players::get_player_is_assigned(controller_num)) {
        return ultramodern::input::connected_device_info_t{
            .connected_device = ultramodern::input::Device::Controller,
            .connected_pak = ultramodern::input::Pak::RumblePak,
        };
    }

    return ultramodern::input::connected_device_info_t{
        .connected_device = ultramodern::input::Device::None,
        .connected_pak = ultramodern::input::Pak::None,
    };
}

SDL_Window* window;
// --window <w>x<h>: the size the window opens at. Without it, recompui::opening_window_size picks one from the display
// and the graphics settings: the desktop's shape under Aspect Ratio Expand (which widens the picture to the window, so
// a 4:3 window showed a 4:3 picture with Expand on), 4:3 under Original, inside the display's usable area.
static int window_width = 1600;
static int window_height = 1200;
static bool window_size_given = false;

ultramodern::renderer::WindowHandle create_window(ultramodern::gfx_callbacks_t::gfx_data_t) {
    uint32_t flags = SDL_WINDOW_RESIZABLE;

#if defined(__APPLE__)
    flags |= SDL_WINDOW_METAL;
#elif defined(RT64_SDL_WINDOW_VULKAN)
    flags |= SDL_WINDOW_VULKAN;
#endif

    if (!window_size_given) {
        recompui::opening_window_size(window_width, window_height);
    }

    window = SDL_CreateWindow(std::string{ marioparty::program_name }.c_str(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        window_width, window_height, flags);
    if (window == nullptr) {
        exit_error("Failed to create window: %s\n", SDL_GetError());
    }

#if defined(__linux__)
    // On Windows SDL gives the window the executable's icon (icons/app.rc). Elsewhere the window has none until it is
    // given one: icons/icon.bmp, built in (CMakeLists.txt; tools/icon.py makes it).
    if (SDL_Surface* icon = SDL_LoadBMP_RW(SDL_RWFromConstMem(window_icon_bmp, (int)window_icon_bmp_size), 1)) {
        SDL_SetWindowIcon(window, icon);
        SDL_FreeSurface(icon);
    }
#endif

    SDL_SysWMinfo wmInfo;
    SDL_VERSION(&wmInfo.version);
    SDL_GetWindowWMInfo(window, &wmInfo);

#if defined(_WIN32)
    return ultramodern::renderer::WindowHandle{ wmInfo.info.win.window, GetCurrentThreadId() };
#elif defined(__linux__) || defined(__ANDROID__) || defined(__EMSCRIPTEN__)
    // In a browser the window is the page's canvas, sized by the page.
    return ultramodern::renderer::WindowHandle{ window };
#elif defined(__APPLE__)
    SDL_MetalView view = SDL_Metal_CreateView(window);
    return ultramodern::renderer::WindowHandle{ wmInfo.info.cocoa.window, SDL_Metal_GetLayer(view) };
#else
    static_assert(false && "Unimplemented");
#endif
}

void update_gfx(void*) {
    recompinput::handle_events();
}

static SDL_AudioCVT audio_convert;
static SDL_AudioDeviceID audio_device = 0;

// Samples come in at the game's rate and go out at the device's, both stereo floats.
static uint32_t sample_rate = 48000;
static uint32_t output_sample_rate = 48000;
constexpr uint32_t input_channels = 2;
static uint32_t output_channels = 2;

// A few frames of each buffer are repeated at the start of the next, so the resampler has context across buffers,
// and the frames they turn into are dropped again.
constexpr uint32_t duplicated_input_frames = 4;
static uint32_t discarded_output_frames;

constexpr uint32_t bytes_per_frame = input_channels * sizeof(float);

// The page plays through N64Recomp-browser's audio output (frontend/audio_output.h), not SDL's queue: Emscripten's
// SDL2 plays from the page's thread, where WebGPU's work runs, and its sound broke up whenever that thread was busy.
// Both take and count whole output frames.
#ifdef __EMSCRIPTEN__
static uint64_t get_queued_audio_bytes() {
    return uint64_t(n64recomp_browser::audio::queued_frames()) * output_channels * sizeof(float);
}

static void queue_audio(const float* samples, uint32_t byte_count) {
    n64recomp_browser::audio::queue(samples, byte_count / (output_channels * sizeof(float)));
}
#else
static uint64_t get_queued_audio_bytes() {
    return SDL_GetQueuedAudioSize(audio_device);
}

static void queue_audio(const float* samples, uint32_t byte_count) {
    SDL_QueueAudio(audio_device, samples, byte_count);
}
#endif

#ifdef __EMSCRIPTEN__
// How many retraces of the queue a page's osAiGetLength leaves out (get_frames_remaining), so how deep the queue is kept.
constexpr uint32_t page_queue_retraces = 3;

// A hold longer than the queue runs it dry, and the game takes about a second to make it deep again. The boot has two
// such holds 0.3 s apart, the first in its silence and the second as its first music starts, which broke up. So while
// what the game plays is silent, silence fills the queue at once: nothing is heard but the next sound, up to 50 ms late.
static void fill_queue_in_silence(const int16_t* audio_data, size_t sample_count) {
    constexpr int silent = 32; // of 32768, -60 dB
    size_t target = page_queue_retraces * output_sample_rate / 60;
    size_t queued = n64recomp_browser::audio::queued_frames();
    if (queued >= target || !std::all_of(audio_data, audio_data + sample_count,
            [](int16_t sample) { return sample > -silent && sample < silent; })) {
        return;
    }
    static std::vector<float> silence;
    silence.assign((target - queued) * output_channels, 0.0f);
    n64recomp_browser::audio::queue(silence.data(), target - queued);
}
#endif

void queue_samples(int16_t* audio_data, size_t sample_count) {
#ifdef __EMSCRIPTEN__
    fill_queue_in_silence(audio_data, sample_count);
#endif
    uint64_t cur_queued_microseconds = get_queued_audio_bytes() / (output_channels * sizeof(float)) * 1000000 / output_sample_rate;

    static std::vector<float> swap_buffer;
    static std::array<float, duplicated_input_frames * input_channels> duplicated_sample_buffer;

    size_t resampled_sample_count = sample_count + duplicated_input_frames * input_channels;
    size_t max_sample_count = std::max(resampled_sample_count, resampled_sample_count * audio_convert.len_mult);
    if (max_sample_count > swap_buffer.size()) {
        swap_buffer.resize(max_sample_count);
    }

    for (size_t i = 0; i < duplicated_input_frames * input_channels; i++) {
        swap_buffer[i] = duplicated_sample_buffer[i];
    }

    // The game's samples are 16-bit, its channels in order; the Sound tab's main volume scales them.
    // A game going back is silent.
    float cur_main_volume = mp_rewind::rewinding() ? 0.0f : recompui::config::sound::get_main_volume() / 100.0f;
    for (size_t i = 0; i < sample_count; i += input_channels) {
        swap_buffer[i + 0 + duplicated_input_frames * input_channels] = audio_data[i + 0] * (1.0f / 32768.0f) * cur_main_volume;
        swap_buffer[i + 1 + duplicated_input_frames * input_channels] = audio_data[i + 1] * (1.0f / 32768.0f) * cur_main_volume;
    }
    // And Fast-Forward Volume, while the game is faster.
    mp_fast_forward::scale_sound(swap_buffer.data() + duplicated_input_frames * input_channels,
        sample_count / input_channels, input_channels);

    assert(sample_count > duplicated_input_frames * input_channels);
    for (size_t i = 0; i < duplicated_input_frames * input_channels; i++) {
        duplicated_sample_buffer[i] = swap_buffer[i + sample_count];
    }

    audio_convert.buf = reinterpret_cast<Uint8*>(swap_buffer.data());
    audio_convert.len = (sample_count + duplicated_input_frames * input_channels) * sizeof(swap_buffer[0]);

    if (SDL_ConvertAudio(&audio_convert) < 0) {
        printf("Error using SDL audio converter: %s\n", SDL_GetError());
        throw std::runtime_error("Error using SDL audio converter");
    }

    uint32_t num_bytes_to_queue = audio_convert.len_cvt - output_channels * discarded_output_frames * sizeof(swap_buffer[0]);
    // Whole frames, or an odd count would swap left and right.
    float* samples_to_queue = swap_buffer.data() + output_channels * (discarded_output_frames / 2);

    // With more than 100 ms queued (the window was dragged, a slow boot), drop samples to catch up, whole frames only:
    // SDL's queue is a byte stream, so a part of one would put every sample queued after it out of step, read as noise.
    uint32_t skip_factor = cur_queued_microseconds / 100000;
    if (skip_factor != 0) {
        uint32_t skip_ratio = 1 << skip_factor;
        uint32_t output_frame_bytes = output_channels * sizeof(swap_buffer[0]);
        num_bytes_to_queue = num_bytes_to_queue / skip_ratio / output_frame_bytes * output_frame_bytes;
        for (size_t i = 0; i < num_bytes_to_queue / (output_channels * sizeof(swap_buffer[0])); i++) {
            samples_to_queue[2 * i + 0] = samples_to_queue[2 * skip_ratio * i + 0];
            samples_to_queue[2 * i + 1] = samples_to_queue[2 * skip_ratio * i + 1];
        }
    }

    queue_audio(samples_to_queue, num_bytes_to_queue);
}

// The frames queued, at the game's rate. Mario Party Trinity reads it too, for its guests' own osAiGetLength.
size_t queued_game_frames() {
    return static_cast<size_t>(get_queued_audio_bytes() / (output_channels * sizeof(float)) * sample_rate / output_sample_rate);
}

// What osAiGetLength reads: the frames queued, less a retrace's worth, so that the game makes enough to cover a late
// one. The game's audio manager makes a full buffer each retrace until this reads more than one and 184 frames, so the
// queue is that deep plus what is taken off here.
// A page takes off three retraces, as Mario Party 1 and 2 do everywhere: its audio thread and the game's wait on the
// browser's for 5-30 ms now and then, and with one retrace off, the queue was down to about 23 ms before each buffer
// and ran dry in them, in Firefox several times a minute. Two more retraces are 33 ms, which leaves the queue below
// the 100 ms from which queue_samples drops samples.
size_t get_frames_remaining() {
#ifdef __EMSCRIPTEN__
    constexpr size_t offset_retraces = page_queue_retraces;
#else
    constexpr size_t offset_retraces = 1;
#endif
    size_t queued = queued_game_frames();
    size_t offset = offset_retraces * (sample_rate / 60);
    return queued > offset ? queued - offset : 0;
}

void update_audio_converter() {
    if (SDL_BuildAudioCVT(&audio_convert, AUDIO_F32, input_channels, sample_rate, AUDIO_F32, output_channels, output_sample_rate) < 0) {
        printf("Error creating SDL audio converter: %s\n", SDL_GetError());
        throw std::runtime_error("Error creating SDL audio converter");
    }
    discarded_output_frames = duplicated_input_frames * output_sample_rate / sample_rate;
}

void set_frequency(uint32_t freq) {
    sample_rate = freq;
    update_audio_converter();
}

void reset_audio(uint32_t output_freq) {
#ifdef __EMSCRIPTEN__
    output_freq = n64recomp_browser::audio::open(output_channels);
#else
    SDL_AudioSpec spec_desired{
        .freq = (int)output_freq,
        .format = AUDIO_F32,
        .channels = (Uint8)output_channels,
        .silence = 0,
        .samples = 0x100, // small, for the latency of SDL's own buffering
        .padding = 0,
        .size = 0,
        .callback = nullptr,
        .userdata = nullptr
    };

    audio_device = SDL_OpenAudioDevice(nullptr, false, &spec_desired, nullptr, 0);
    if (audio_device == 0) {
        exit_error("SDL error opening audio device: %s\n", SDL_GetError());
    }
    SDL_PauseAudioDevice(audio_device, 0);
#endif

    output_sample_rate = output_freq;
    update_audio_converter();
}

// The audio microcode, n_aspMain, recompiled by RSPRecomp from n_aspMain.us.toml (tools/recompile.sh). Graphics tasks go to RT64.
extern RspUcodeFunc n_aspMain_run;

RspUcodeFunc* get_rsp_microcode(const OSTask* task) {
    switch (task->t.type) {
    case M_AUDTASK:
        return n_aspMain_run;
    default:
        fprintf(stderr, "Unknown task: %" PRIu32 "\n", task->t.type);
        return nullptr;
    }
}

extern "C" void recomp_entrypoint(uint8_t* rdram, recomp_context* ctx);
gpr get_entrypoint_address();

std::vector<recomp::GameEntry> supported_games = {
    {
        // XXH3 of Mario Party 3 (USA), SHA-1 6beb80ff822b96bcf85dcdb512e8b2b7969d8259. Its code is stored uncompressed.
        .rom_hash = 0x39f865d6ec68e629ULL,
        .internal_name = "MarioParty3",
        .display_name = "Mario Party 3",
        .game_id = u8"marioparty3.n64.us.1.0",
        .mod_game_id = "marioparty3",
        // 16 Kbit of EEPROM (the decomp's src/eeprom.c).
        .save_type = recomp::SaveType::Eep16k,
        .thumbnail_bytes = std::span<const char>(icon_bytes),
        .is_enabled = true,
        .entrypoint_address = get_entrypoint_address(),
        .entrypoint = recomp_entrypoint,
    },
};

// The game's threads (the decomp's src/1060.c, src/graphics.c, src/siman.c, the audio's in each overlay that plays its
// own, e.g. ovl_80_shared_board) and libultra's
// managers.
static std::string game_thread_name(const OSThread* t) {
    std::string name = "[Game] ";

    switch (t->id) {
        case 0:
            switch (t->priority) {
                case 150:
                    name += "PIMGR";
                    break;

                case 254:
                    name += "VIMGR";
                    break;

                default:
                    name += std::to_string(t->id);
                    break;
            }
            break;

        case 1:
            name += "IDLE";
            break;

        case 3:
            name += "MAIN";
            break;

        case 0x10:
            name += "GFX";
            break;

        case 0x14:
            name += "SI";
            break;

        case 0x64:
        case 0x65:
            name += "AUDIO";
            break;

        default:
            name += std::to_string(t->id);
            break;
    }

    return name;
}

// --boot (development): start the game on the launcher's first frame, as its Start Game option does, so a run
// needs nobody at the window. Needs the ROM already stored.
static bool autoboot = false;

void on_launcher_update(recompui::LauncherMenu*) {
    static bool done = false;
    if (!autoboot || done) {
        return;
    }
    done = true;
    std::u8string game_id = supported_games[0].game_id;
    if (!recomp::is_rom_valid(game_id)) {
        fprintf(stderr, "--boot: no valid stored ROM, staying in the launcher\n");
        return;
    }
    recomp::start_game(game_id, "");
    recompui::hide_all_contexts();
}

// The start menu: add_default_options()'s, with Online under Start Game (lib/mario-party-engine/docs/netplay.md, The
// Online menu), on a page only when its address asks for it (docs/web.md). A page has no Mods and no Exit, as
// add_default_options() leaves them out there (N64Recomp-browser's patches/RecompFrontend.patch): a page has no mods,
// and a program that ends leaves the page dead.
static void add_start_menu_options(recompui::GameOptionsMenu* menu, const recomp::GameEntry& game) {
    menu->add_start_game_or_load_rom_option();
    mp_netplay_menu::add_option(menu, game.game_id, game.mod_game_id, true);
    menu->add_setup_controls_option();
    menu->add_settings_option();
#ifndef __EMSCRIPTEN__
    menu->add_mods_option();
    menu->add_exit_option();
#endif
}

void on_launcher_init(recompui::LauncherMenu* menu) {
    const recomp::GameEntry& game = supported_games[0];
    auto game_options_menu = menu->init_game_options_menu(game.game_id, game.mod_game_id, game.display_name, game.thumbnail_bytes);
    add_start_menu_options(game_options_menu, game);
    mp_launcher_background::set(menu, std::span<const char>(launcher_background_bytes));
}

void enable_texture_pack(recomp::mods::ModContext& context, const recomp::mods::ModHandle& mod) {
    recompui::renderer::enable_texture_pack(context, mod);
}

void disable_texture_pack(recomp::mods::ModContext&, const recomp::mods::ModHandle& mod) {
    recompui::renderer::disable_texture_pack(mod);
}

void reorder_texture_pack(recomp::mods::ModContext&) {
    recompui::renderer::trigger_texture_pack_update();
}

int main(int argc, char** argv) {
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--boot") == 0) {
            autoboot = true;
        }
        else if (strcmp(argv[i], "--window") == 0 && i + 1 < argc) {
            sscanf(argv[++i], "%dx%d", &window_width, &window_height);
            window_size_given = true;
        }
    }

    recomp::Version project_version{};
    if (!recomp::Version::from_string(version_string, project_version)) {
        ultramodern::error_handling::message_box(("Invalid version string: " + version_string).c_str());
        return EXIT_FAILURE;
    }

#if (defined(__linux__) || defined(_WIN32)) && !defined(__EMSCRIPTEN__)
    // RecompFrontend finds assets/ (and portable.txt) in the working directory, which a desktop launcher or a shell
    // elsewhere doesn't set to the release's folder: when assets/ isn't there, work from the program's own folder.
    // A dev build run from the repo's root keeps the root, which is where assets/ is.
    {
        std::error_code ec;
        if (!std::filesystem::is_directory("assets", ec)) {
#ifdef _WIN32
            // Windows' longest path, so GetModuleFileNameW never cuts it short; it returns 0 if it fails, and an empty
            // path has no assets/. ec still holds is_directory's "not found", which read_symlink clears on Linux.
            std::wstring exe_path(32768, L'\0');
            exe_path.resize(GetModuleFileNameW(nullptr, exe_path.data(), static_cast<DWORD>(exe_path.size())));
            std::filesystem::path exe_dir = std::filesystem::path(exe_path).parent_path();
            ec.clear();
#else
            std::filesystem::path exe_dir = std::filesystem::read_symlink("/proc/self/exe", ec).parent_path();
#endif
            if (!ec && std::filesystem::is_directory(exe_dir / "assets", ec)) {
                std::filesystem::current_path(exe_dir, ec);
            }
        }
    }
#endif

#ifdef _WIN32
    timeBeginPeriod(1);
    SetConsoleOutputCP(CP_UTF8);
    // wasapi; directsound has had sample queueing issues. One already set wins, so a test can record the game's sound
    // with SDL's disk driver (SDL_AUDIODRIVER=disk, SDL_DISKAUDIOFILE) instead of playing it.
    SDL_setenv("SDL_AUDIODRIVER", "wasapi", false);
#endif

#ifndef __EMSCRIPTEN__
    NFD_Init();
#endif

    recompui::programconfig::set_program_name(std::string{ marioparty::program_name });
    recompui::programconfig::set_program_id(std::u8string{ marioparty::program_id });

    // From here a crash in a Windows build writes a report and a minidump into the config folder and names them in a
    // box (lib/mario-party-engine/src/crash_report.cpp).
    mp_crash_report::install(recompui::file::get_app_folder_path(), std::string{ marioparty::program_name } + " v" + version_string);
    // The scene words a crash report reads from the game's RAM: omovl, omovlhis (12 entries) and omovlhisidx.
    mp_crash_report::scenes(0x800CE200, 0x800D2010, 0x800A1768, 12);

    SDL_InitSubSystem(SDL_INIT_AUDIO);
    reset_audio(48000);

    std::u8string controller_db_path = (recompui::file::get_program_path() / "recompcontrollerdb.txt").u8string();
    if (SDL_GameControllerAddMappingsFromFile(reinterpret_cast<const char*>(controller_db_path.c_str())) < 0) {
        fprintf(stderr, "Failed to load controller mappings: %s\n", SDL_GetError());
    }

    recompui::register_primary_font("ChiaroNormal.otf", "Chiaro");
    recompui::register_extra_font("ChiaroBold.otf");

    recomp::register_config_path(recompui::file::get_app_folder_path());

    for (const auto& game : supported_games) {
        recomp::register_game(game);
    }
    mp_launcher_rom::import(argc, argv, supported_games[0].game_id);

    recompui::register_ui_exports();

    marioparty::register_overlays();
    marioparty::register_patches();

    // Up to four players, each assigned a pad (or the keyboard) on the controls page's Assign players, which is then
    // their own port (get_connected_device_info): a party of four people, a 2 vs 2 minigame. Until players are assigned
    // each pad plays a port of its own in the order the pads were connected and the keyboard plays port 1, with
    // RECOMPINPUT_SINGLE_PLAYER_UNTIL_ASSIGNED and RECOMPINPUT_PADS_IN_ORDER (CMakeLists.txt). Who the computer plays
    // is the game's own setting, as on a console.
    recompinput::players::set_single_player_mode(false);
    recompinput::players::set_player_count_range(1, 4);

    marioparty::init_config();
    mp_rewind::init();
    marioparty::init_netplay();

    recompui::register_launcher_init_callback(on_launcher_init);
    recompui::register_launcher_update_callback(on_launcher_update);

    recomp::rsp::callbacks_t rsp_callbacks{
        .get_rsp_microcode = get_rsp_microcode,
    };

    // Presented at the VI, not early: the game draws each frame in several RSP tasks (src/graphics.c's swap chain:
    // the ground, then the shadows, the characters and the text), and RT64's early present shows a framebuffer as soon
    // as any of them ends, so the screen flickers between parts of a frame.
    ultramodern::renderer::callbacks_t renderer_callbacks{
        .create_render_context = [](uint8_t* rdram, ultramodern::renderer::WindowHandle window_handle, bool developer_mode) {
            // Render to RAM is off: the game's CPU never reads a frame it drew (a board turn, a minigame's instructions,
            // the minigame and back to the board draw as they do with it), so the copy into RDRAM at the end of every one
            // of the RSP tasks a frame is drawn in is only a cost. On the page each copy waits for the browser's readback:
            // uncapped in Chrome, Ice Rink Risk made the game's own 30 frames a second either way, and 335-336 presents a
            // second with the copy and 341-344 without it. On the desktop it is a second draw of every frame (Rush 2049's
            // and Super Mario 64's Copy Frames to RAM, Off by default).
            recompui::renderer::set_render_to_ram(false);
            return recompui::renderer::create_render_context(rdram, window_handle, ultramodern::renderer::PresentationMode::SkipBuffering, developer_mode);
        },
    };

    ultramodern::gfx_callbacks_t gfx_callbacks{
        .create_gfx = create_gfx,
        .create_window = create_window,
        .update_gfx = update_gfx,
    };

    ultramodern::audio_callbacks_t audio_callbacks{
        .queue_samples = queue_samples,
        .get_frames_remaining = get_frames_remaining,
        .set_frequency = set_frequency,
    };

    ultramodern::input::callbacks_t input_callbacks{
        .poll_input = recompinput::poll_inputs,
        .get_input = recompinput::profiles::get_n64_input,
        .set_rumble = recompinput::set_rumble,
        .get_connected_device_info = get_connected_device_info,
    };

    ultramodern::events::callbacks_t thread_callbacks{
        .vi_callback = mp_fast_forward::retrace, // and the rumble
        .gfx_init_callback = nullptr,
    };

    ultramodern::error_handling::callbacks_t error_handling_callbacks{
        .message_box = recompui::message_box,
    };

    // Texture packs: an .rtz holding an rt64.json.
    recomp::mods::ModContentType texture_pack_content_type{
        .content_filename = "rt64.json",
        .allow_runtime_toggle = true,
        .on_enabled = enable_texture_pack,
        .on_disabled = disable_texture_pack,
        .on_reordered = reorder_texture_pack,
    };
    auto texture_pack_content_type_id = recomp::mods::register_mod_content_type(texture_pack_content_type);
    recomp::mods::register_mod_container_type("rtz", std::vector{ texture_pack_content_type_id }, false);

    // Value-initialized: the runtime calls create_window only while cfg.window_handle is empty.
    recomp::Configuration cfg{};
    // Online play's Start starts the program again into the match, with --game (the engine's relaunch.h).
    cfg.argc = argc;
    cfg.argv = argv;
    cfg.project_version = project_version;
    cfg.rsp_callbacks = rsp_callbacks;
    cfg.renderer_callbacks = renderer_callbacks;
    cfg.audio_callbacks = audio_callbacks;
    cfg.input_callbacks = input_callbacks;
    cfg.gfx_callbacks = gfx_callbacks;
    cfg.events_callbacks = thread_callbacks;
    cfg.error_handling_callbacks = error_handling_callbacks;
    cfg.threads_callbacks = { .get_game_thread_name = game_thread_name };
    recomp::start(cfg);

#ifndef __EMSCRIPTEN__
    NFD_Quit();
#endif

#ifdef _WIN32
    timeEndPeriod(1);
#endif

    return EXIT_SUCCESS;
}
