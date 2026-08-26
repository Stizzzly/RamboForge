#include <SDL3/SDL.h>
#include <imgui.h>
#include <backends/imgui_impl_sdl3.h>
#include <backends/imgui_impl_sdlrenderer3.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#include "audio_sink.hpp"
#include "console/console.hpp"
#include "debugger_ui.hpp"
#include "game_library.hpp"
#include "input_bindings.hpp"
#include "rom_metadata.hpp"
#include "video_presenter.hpp"

namespace ramboforge::app
{

class Application
{
public:
    Application()
        : m_library(std::filesystem::path(RAMBOFORGE_SOURCE_DIR) / "roms" / "library"),
          m_metadata(m_library.Root() / ".ramboforge-metadata") {}

    int Run(int argc, char** argv)
    {
        if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO)) return Fail("SDL initialization");
        m_audio.Open();
        m_window = SDL_CreateWindow("RamboForge", 1120, 760, SDL_WINDOW_RESIZABLE);
        m_renderer = m_window ? SDL_CreateRenderer(m_window, nullptr) : nullptr;
        if (!m_window || !m_renderer) return Fail("video output");
        SDL_SetRenderVSync(m_renderer, 1);

        IMGUI_CHECKVERSION(); ImGui::CreateContext();
        auto& io = ImGui::GetIO();
        const auto font = std::filesystem::path(RAMBOFORGE_SOURCE_DIR) / "assets" / "fonts" / "Jura[wght].ttf";
        io.Fonts->AddFontFromFileTTF(font.string().c_str(), 18.0F);
        ImGui::StyleColorsDark(); ImGui::GetStyle().WindowRounding = 8;
        ImGui_ImplSDL3_InitForSDLRenderer(m_window, m_renderer); ImGui_ImplSDLRenderer3_Init(m_renderer);
        m_video = std::make_unique<VideoPresenter>(m_renderer);

        if (argc > 1) Load(argv[1]);
        m_previousTicks = SDL_GetTicksNS();
        while (m_running) Tick();
        Shutdown(); return 0;
    }

private:
    int Fail(const char* operation)
    {
        SDL_Log("Could not create %s: %s", operation, SDL_GetError()); Shutdown(); return 1;
    }

    void Load(const std::filesystem::path& path)
    {
        auto console = std::make_unique<Console>(MachineProfile::Atari2600Ntsc()); std::string error;
        m_activeHash = RomMetadataStore::HashFile(path).value_or("");
        const auto metadata = m_activeHash.empty() ? std::optional<RomMetadata>{} : m_metadata.Find(m_activeHash);
        if (!metadata && m_mapperOverride == CartridgeType::Auto)
        {
            std::ifstream stream(path, std::ios::binary);
            const std::vector<std::uint8_t> image((std::istreambuf_iterator<char>(stream)), {});
            const auto detection = DetectCartridge(image, path.extension().string());
            if (!detection.type) { m_status = detection.diagnostic; return; }
            if (!detection.alternatives.empty())
            {
                m_status = "Mapper is ambiguous. Select an explicit mapper, then open the ROM again.";
                return;
            }
        }
        LoadOptions options;
        if (m_mapperOverride != CartridgeType::Auto) options.cartridgeType = m_mapperOverride;
        else if (metadata) options.cartridgeType = metadata->mapper;
        if (!console->LoadRom(path.string(), options, &error)) { m_status = error; return; }
        if (metadata)
        {
            console->LeftController().SetType(metadata->left);
            console->RightController().SetType(metadata->right);
        }
        m_console = std::move(console); m_activePath = path; m_status.clear(); m_debugger = {};
        m_audio.Reset(); m_previousTicks = SDL_GetTicksNS(); m_pendingColorClocks = 0;
        SDL_SetWindowTitle(m_window, ("RamboForge - " + path.stem().string()).c_str());
    }

    void ReturnToLibrary()
    {
        m_console.reset(); m_audio.Reset(); m_debugger = {}; m_library.Refresh();
        SDL_SetWindowTitle(m_window, "RamboForge");
    }

    void HandleEvents()
    {
        SDL_Event event;
        while (SDL_PollEvent(&event))
        {
            ImGui_ImplSDL3_ProcessEvent(&event);
            if (event.type == SDL_EVENT_QUIT) m_running = false;
            if (!m_console) continue;
            if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat)
            {
                if (event.key.key == SDLK_ESCAPE) { ReturnToLibrary(); continue; }
                if (event.key.key == SDLK_F1) { m_debugger.visible = !m_debugger.visible; m_debugger.paused = m_debugger.visible; continue; }
                if (event.key.key == SDLK_F5 && m_debugger.visible) { m_debugger.paused = !m_debugger.paused; continue; }
                if (event.key.key == SDLK_F10 && m_debugger.paused) m_debugger.stepInstruction = true;
                if (event.key.key == SDLK_F8 && m_debugger.paused) m_debugger.stepCpuCycle = true;
                if (event.key.key == SDLK_F9 && m_debugger.paused) m_debugger.stepColor = true;
                if (event.key.key == SDLK_F7 && m_debugger.paused) m_debugger.stepScanline = true;
            }
            if ((event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_KEY_UP) &&
                !(m_debugger.visible && ImGui::GetIO().WantCaptureKeyboard))
                m_input.HandleKey(*m_console, event.key.key, event.type == SDL_EVENT_KEY_DOWN);
        }
    }

    void Emulate()
    {
        if (!m_console) return;
        if (m_debugger.stepColor) { m_console->ClockColor(); m_debugger.stepColor = false; }
        if (m_debugger.stepCpuCycle) { m_console->StepCpuCycle(); m_debugger.stepCpuCycle = false; }
        if (m_debugger.stepInstruction) { m_console->StepInstruction(); m_debugger.stepInstruction = false; }
        if (m_debugger.stepScanline)
        {
            const auto line = m_console->Tia().Scanline();
            do m_console->ClockColor(); while (m_console->Tia().Scanline() == line);
            m_debugger.stepScanline = false;
        }

        const auto now = SDL_GetTicksNS();
        if (!m_debugger.paused)
        {
            const auto elapsed = std::min<std::uint64_t>(now - m_previousTicks, 50'000'000);
            m_pendingColorClocks += static_cast<double>(elapsed) * m_console->Profile().colorClockHz / 1'000'000'000.0;
            while (m_pendingColorClocks >= 1.0)
            {
                m_console->ClockColor(); m_pendingColorClocks -= 1.0;
                if (m_console->Tia().FrameComplete()) break;
            }
        }
        else m_pendingColorClocks = 0;
        m_previousTicks = now;

        if (m_console->Tia().FrameComplete())
        {
            m_video->Upload(m_console->Tia().CompletedFrame()); m_console->Tia().ClearFrameComplete();
        }
        m_audio.Pump(m_console->Audio(), m_debugger.paused);
    }

    void DrawLibrary()
    {
        ImGuiViewport* viewport = ImGui::GetMainViewport(); ImGui::SetNextWindowPos(viewport->WorkPos);
        ImGui::SetNextWindowSize(viewport->WorkSize); ImGui::Begin("Library", nullptr,
            ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
        ImGui::SetCursorPos(ImVec2(36, 30)); ImGui::SetWindowFontScale(1.7F); ImGui::TextUnformatted("RAMBOFORGE"); ImGui::SetWindowFontScale(1.0F);
        ImGui::TextDisabled("Atari 2600 cartridge library"); ImGui::SameLine();
        if (ImGui::Button("Refresh")) m_library.Refresh();
        ImGui::Separator();
        if (!m_status.empty()) ImGui::TextColored(ImVec4(1,0.4F,0.3F,1), "%s", m_status.c_str());
        if (m_library.Games().empty())
        {
            ImGui::TextWrapped("Place .bin or .a26 images in %s, or pass a ROM path on the command line.", m_library.Root().string().c_str());
        }
        static constexpr std::array mapperTypes{
            CartridgeType::Auto, CartridgeType::Rom2K, CartridgeType::Rom4K,
            CartridgeType::Rom4KSC, CartridgeType::F8, CartridgeType::F8SC,
            CartridgeType::F6, CartridgeType::F6SC, CartridgeType::F4,
            CartridgeType::F4SC, CartridgeType::E0, CartridgeType::E7,
            CartridgeType::FE, CartridgeType::ThreeF, CartridgeType::DPC};
        int mapperIndex = static_cast<int>(std::ranges::find(mapperTypes, m_mapperOverride) - mapperTypes.begin());
        if (ImGui::BeginCombo("Mapper override", CartridgeTypeName(m_mapperOverride)))
        {
            for (std::size_t index = 0; index < mapperTypes.size(); ++index)
                if (ImGui::Selectable(CartridgeTypeName(mapperTypes[index]), mapperIndex == static_cast<int>(index)))
                    m_mapperOverride = mapperTypes[index];
            ImGui::EndCombo();
        }
        for (const auto& game : m_library.Games()) if (ImGui::Button(game.title.c_str(), ImVec2(320, 48))) Load(game.path);
        ImGui::End();
    }

    void DrawControllerSettings()
    {
        if (!m_console) return;
        ImGui::SetNextWindowBgAlpha(0.75F); ImGui::Begin("Machine", nullptr, ImGuiWindowFlags_AlwaysAutoResize);
        const char* names[] = {"Disconnected", "Joystick", "Paddles", "Keyboard", "Driving"};
        int left = static_cast<int>(m_console->LeftController().DeviceType());
        int right = static_cast<int>(m_console->RightController().DeviceType());
        if (ImGui::Combo("Left port", &left, names, 5)) m_console->LeftController().SetType(static_cast<ControllerPort::Type>(left));
        if (ImGui::Combo("Right port", &right, names, 5)) m_console->RightController().SetType(static_cast<ControllerPort::Type>(right));
        if (!m_activeHash.empty() && ImGui::Button("Save ROM settings"))
        {
            m_metadata.Set(m_activeHash, {m_console->InsertedCartridge()->Type(),
                m_console->LeftController().DeviceType(), m_console->RightController().DeviceType()});
            m_metadata.Save();
        }
        ImGui::TextDisabled("Arrows/Space: P0   WASD/LShift: P1");
        ImGui::TextDisabled("F2 Select   F3 Reset   F1 Debugger"); ImGui::End();
    }

    void Render()
    {
        ImGui_ImplSDLRenderer3_NewFrame(); ImGui_ImplSDL3_NewFrame(); ImGui::NewFrame();
        if (!m_console) DrawLibrary();
        else { DrawControllerSettings(); DrawDebugger(*m_console, m_debugger); }
        ImGui::Render(); SDL_SetRenderDrawColor(m_renderer, 5, 7, 12, 255); SDL_RenderClear(m_renderer);
        if (m_console && m_video->HasFrame()) m_video->Draw();
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), m_renderer); SDL_RenderPresent(m_renderer);
    }

    void Tick() { HandleEvents(); Emulate(); Render(); SDL_Delay(1); }

    void Shutdown()
    {
        m_video.reset(); m_console.reset();
        if (ImGui::GetCurrentContext()) { ImGui_ImplSDLRenderer3_Shutdown(); ImGui_ImplSDL3_Shutdown(); ImGui::DestroyContext(); }
        SDL_DestroyRenderer(m_renderer); SDL_DestroyWindow(m_window); m_renderer = nullptr; m_window = nullptr;
        if (SDL_WasInit(0)) SDL_Quit();
    }

    SDL_Window* m_window{nullptr}; SDL_Renderer* m_renderer{nullptr}; bool m_running{true};
    GameLibrary m_library; RomMetadataStore m_metadata; std::unique_ptr<Console> m_console; std::unique_ptr<VideoPresenter> m_video;
    AudioSink m_audio; InputBindings m_input; DebuggerState m_debugger; std::filesystem::path m_activePath;
    std::string m_status; std::string m_activeHash; std::uint64_t m_previousTicks{0}; double m_pendingColorClocks{0};
    CartridgeType m_mapperOverride{CartridgeType::Auto};
};

} // namespace ramboforge::app

int main(int argc, char** argv) { return ramboforge::app::Application{}.Run(argc, argv); }
