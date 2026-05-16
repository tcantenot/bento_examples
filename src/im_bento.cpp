#define IMGUI_DEFINE_MATH_OPERATORS
#include <imgui.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>
#include <imgui_internal.h> // ImGuiWindow, ImGui::FindWindowByName

#include <d3d11.h>
#include <tchar.h>

#define BT_IMPLEMENTATION
#include "bento.h"

static ID3D11Device *           g_pd3dDevice        = nullptr;
static ID3D11DeviceContext *    g_pd3dDeviceContext = nullptr;
static IDXGISwapChain *         g_pSwapChain        = nullptr;
static bool                     g_SwapChainOccluded = false;
static UINT                     g_ResizeWidth = 0, g_ResizeHeight = 0;
static ID3D11RenderTargetView * g_mainRenderTargetView = nullptr;

static bool           CreateDeviceD3D(HWND hWnd);
static void           CleanupDeviceD3D();
static void           CreateRenderTarget();
static void           CleanupRenderTarget();
static LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
static void           SetupImGuiStyle();

struct UINode
{
    BtLayoutElement e     = {};
    const char *    label = nullptr;
};

enum ENode
{
    ENode_Root,
    ENode_T,
    ENode_Splitter_T_LCR,
    ENode_LCR,
    ENode_L,
    ENode_Splitter_L_C,
    ENode_C,
    ENode_M,
    ENode_MB,
    ENode_Splitter_M_MB,
    ENode_Splitter_C_R,
    ENode_R,
    ENode_Splitter_LCR_B,
    ENode_B,

    ENode_COUNT
};

static const char * s_debug_infos_window_name = "Debug infos";

void ImGui_RenderLayout(const BtLayoutElement * node, const BtLayoutConfig * config, const BtSplitterState * splitter_state)
{
    ImGui::SetCursorScreenPos(ImVec2(node->x, node->y));

    if(node->type == BT_LAYOUT_ELEMENT_TYPE_SPLITTER)
    {
        const bool b_is_active_splitter = (splitter_state->active_splitter == node);
        const bool b_active             = b_is_active_splitter && splitter_state->dragged;
        const bool b_hovered            = b_is_active_splitter && splitter_state->hovered;

        const bool b_can_resize = bt_can_splitter_resize(config, node, 1.f) || bt_can_splitter_resize(config, node, -1.f);

        if(b_active || b_hovered)
        {
            const bool b_x_axis = node->links.parent->desc.layout_dir == BT_LAYOUT_DIR_LEFT_TO_RIGHT;
            if(b_can_resize)
                ImGui::SetMouseCursor(b_x_axis ? ImGuiMouseCursor_ResizeEW : ImGuiMouseCursor_ResizeNS);
            else
                ImGui::SetMouseCursor(ImGuiMouseCursor_NotAllowed);
        }

        ImU32 color;
        if(!b_can_resize)
            color = IM_COL32(255, 0, 0, 255);
        else if(b_active)
            color = ImGui::GetColorU32(ImGuiCol_SeparatorActive);
        else if(b_hovered)
            color = ImGui::GetColorU32(ImGuiCol_SeparatorHovered);
        else
            color = ImGui::GetColorU32(ImGuiCol_Separator);

        ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(node->x, node->y), ImVec2(node->x + node->w, node->y + node->h), color);

        return;
    }

    const UINode * ui_node = reinterpret_cast<const UINode *>(node->desc.userdata);

    const bool b_is_leaf = (node->links.first_child == nullptr);

    ImGui::BeginChild(ImGui::GetID(node), ImVec2(node->w, node->h), ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

    if(!b_is_leaf)
    {
        // Display non-leaf nodes infos into another window
        ImGui::Begin(s_debug_infos_window_name);
        ImGui::Spacing();
    }

    {
        ImGui::CollapsingHeader(ui_node->label, ImGuiTreeNodeFlags_Leaf);

        if(ImGui::BeginTable(
               "##LayoutElementInfo", 2, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoHostExtendX
           ))
        {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Text("Pos");
            ImGui::TableNextColumn();
            ImGui::Text("(%.2f, %.2f)", node->x, node->y);

            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Text("Size");
            ImGui::TableNextColumn();
            ImGui::Text("(%.2f, %.2f)", node->w, node->h);

            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Text("Min size");
            ImGui::TableNextColumn();
            ImGui::Text("(%.2f, %.2f)", node->min_w, node->min_h);

            const auto sizing_info_ui = [&](const char * axis, const BtAxisSizing & s)
            {
                const auto bound_to_str = [](float v, char * buf, int n)
                {
                    if(v >= FLT_MAX)
                    {
                        snprintf(buf, n, "inf");
                    }
                    else
                    {
                        snprintf(buf, n, "%.0f", v);
                    }
                };

                char min_buf[16], max_buf[16];
                bound_to_str(s.min_max.min, min_buf, sizeof(min_buf));
                bound_to_str(s.min_max.max, max_buf, sizeof(max_buf));
                const bool has_constraints = s.min_max.min > 0.f || s.min_max.max < FLT_MAX;

                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::Text(axis);
                ImGui::TableNextColumn();
                if(s.basis == BT_BASIS_FIXED)
                {
                    if(has_constraints)
                        ImGui::Text("Fixed(%.0f) | g: %g | s: %g | [%s, %s]", s.value.fixed, s.grow, s.shrink, min_buf, max_buf);
                    else
                        ImGui::Text("Fixed(%.0f) | g: %g | s: %g", s.value.fixed, s.grow, s.shrink);
                }
                else if(s.basis == BT_BASIS_PERCENT)
                {
                    if(has_constraints)
                        ImGui::Text("Percent(%.0f%%) | g: %g | s: %g | [%s, %s]", s.value.percent * 100.f, s.grow, s.shrink, min_buf, max_buf);
                    else
                        ImGui::Text("Percent(%.0f%%) | g: %g | s: %g", s.value.percent * 100.f, s.grow, s.shrink);
                }
                else // BT_BASIS_AUTO
                {
                    if(has_constraints)
                        ImGui::Text("Auto | g: %g | s: %g | [%s, %s]", s.grow, s.shrink, min_buf, max_buf);
                    else
                        ImGui::Text("Auto | g: %g | s: %g", s.grow, s.shrink);
                }
            };

            sizing_info_ui("Sizing w", node->desc.sizing_w);
            sizing_info_ui("Sizing h", node->desc.sizing_h);

            if(!b_is_leaf)
            {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::Text("Padding");
                ImGui::TableNextColumn();
                ImGui::Text("l: %d | r: %d | b: %d | t: %d", node->desc.padding.l, node->desc.padding.r, node->desc.padding.b, node->desc.padding.t);

                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::Text("Child gap");
                ImGui::TableNextColumn();
                ImGui::Text("%d", node->desc.child_gap);
            }

            ImGui::EndTable();
        }
    }

    if(!b_is_leaf)
    {
        ImGui::End();
    }

    // Render children recursively
    for(BtLayoutElement * child = node->links.first_child; child != nullptr; child = child->links.next_sibling)
        ImGui_RenderLayout(child, config, splitter_state);

    ImGui::EndChild();
}

void ShowImBentoDemo()
{
    // -------------------------
    // |           T           |
    // -------------------------
    // | L |               | R |
    // |   |               |   |
    // |   |       M       |   |
    // |   |               |   |
    // |   |               |   |
    // |   |---------------|   |
    // |   |       MB      |   |
    // -------------------------
    // |           B           |
    // -------------------------

    ImGui::SetNextWindowPos(ImVec2(1350, 50), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(0, 720), ImGuiCond_FirstUseEver);
    ImGui::Begin(s_debug_infos_window_name);
    ImGui::Text("Version: %s", BT_VERSION_STR);
    ImGui::End();

    const char * window_name = "ImBento";

    ImVec2 window_content_rect_min = ImVec2(0, 0);
    ImVec2 window_content_rect_dim = ImVec2(0, 0);
    if(ImGuiWindow * window = ImGui::FindWindowByName(window_name))
    {
        window_content_rect_min = window->ContentRegionRect.Min;
        window_content_rect_dim = window->ContentRegionRect.Max - window->ContentRegionRect.Min;
    }

    const float root_element_x = window_content_rect_min.x;
    const float root_element_y = window_content_rect_min.y;
    const float root_element_w = window_content_rect_dim.x;
    const float root_element_h = window_content_rect_dim.y;

    static UINode nodes[ENode_COUNT];

    static BtLayoutConfig layout_config = {};

    static bool sb_layout_initialized = false;

    if(!sb_layout_initialized)
    {
        // Note: clear existing links
        {
            for(int i = 0; i < ENode_COUNT; i++)
                bt_clear_layout_element_links(&nodes[i].e);
        }

        BtLayoutSetupContext layout_setup_ctx = {};
        bt_begin_layout(&layout_setup_ctx);

        if(BtLayoutElementDesc * root = bt_begin_layout_element(&layout_setup_ctx, &nodes[ENode_Root].e))
        {
            nodes[ENode_Root].label = "Root";
            root->layout_dir        = BT_LAYOUT_DIR_TOP_TO_BOTTOM;
            root->padding           = { 10, 10, 10, 10 };
            root->child_gap         = 2;
            root->userdata          = &nodes[ENode_Root];

            if(BtLayoutElementDesc * top = bt_begin_layout_element(&layout_setup_ctx, &nodes[ENode_T].e))
            {
                nodes[ENode_T].label = "Top";
                top->sizing_w        = {
                    .basis = BT_BASIS_AUTO, .min_max = { 150, 0 },
                         .grow = 2.f, .shrink = 1.f
                };
                top->sizing_h = {
                    .basis = BT_BASIS_PERCENT, .value = { .percent = 0.15f },
                         .min_max = { 150, 200 },
                         .grow = 1.f, .shrink = 1.f
                };
                top->userdata = &nodes[ENode_T];
                bt_end_layout_element(&layout_setup_ctx);
            }

            bt_splitter(&layout_setup_ctx, &nodes[ENode_Splitter_T_LCR].e, 2, 15);

            if(BtLayoutElementDesc * lcr = bt_begin_layout_element(&layout_setup_ctx, &nodes[ENode_LCR].e))
            {
                nodes[ENode_LCR].label = "LCR";
                lcr->layout_dir        = BT_LAYOUT_DIR_LEFT_TO_RIGHT;
                lcr->sizing_w          = { .basis = BT_BASIS_AUTO, .grow = 1.f, .shrink = 1.f };
                lcr->sizing_h          = { .basis = BT_BASIS_PERCENT, .value = { .percent = 0.6f }, .grow = 1.f, .shrink = 1.f };
                lcr->userdata          = &nodes[ENode_LCR];

                if(BtLayoutElementDesc * left = bt_begin_layout_element(&layout_setup_ctx, &nodes[ENode_L].e))
                {
                    nodes[ENode_L].label = "Left";
                    left->sizing_w       = {
                        .basis = BT_BASIS_AUTO, .min_max = { 150, 0 },
                             .grow = 2.f, .shrink = 2.f
                    };
                    left->sizing_h = {
                        .basis = BT_BASIS_AUTO, .min_max = { 100, 0 },
                             .grow = 1.f, .shrink = 1.f
                    };
                    left->userdata = &nodes[ENode_L];
                    bt_end_layout_element(&layout_setup_ctx);
                }

                bt_splitter(&layout_setup_ctx, &nodes[ENode_Splitter_L_C].e, 2, 4);

                if(BtLayoutElementDesc * center = bt_begin_layout_element(&layout_setup_ctx, &nodes[ENode_C].e))
                {
                    nodes[ENode_C].label = "Center";
                    center->layout_dir   = BT_LAYOUT_DIR_TOP_TO_BOTTOM;
                    center->sizing_w     = {
                        .basis = BT_BASIS_PERCENT, .value = { .percent = 0.55f },
                             .min_max = { 150, 0 },
                             .grow = 3.f, .shrink = 1.f
                    };
                    center->sizing_h = { .basis = BT_BASIS_AUTO, .grow = 1.f, .shrink = 1.f };
                    center->userdata = &nodes[ENode_C];

                    if(BtLayoutElementDesc * main_panel = bt_begin_layout_element(&layout_setup_ctx, &nodes[ENode_M].e))
                    {
                        nodes[ENode_M].label = "Main";
                        main_panel->sizing_w = { .basis = BT_BASIS_AUTO, .grow = 1.f, .shrink = 1.f };
                        main_panel->sizing_h = {
                            .basis = BT_BASIS_PERCENT, .value = { .percent = 0.7f },
                                 .min_max = { 200, 0 },
                                 .grow = 1.f, .shrink = 1.f
                        };
                        main_panel->userdata = &nodes[ENode_M];
                        bt_end_layout_element(&layout_setup_ctx);
                    }

                    bt_splitter(&layout_setup_ctx, &nodes[ENode_Splitter_M_MB].e, 2, 4);

                    if(BtLayoutElementDesc * main_bottom = bt_begin_layout_element(&layout_setup_ctx, &nodes[ENode_MB].e))
                    {
                        nodes[ENode_MB].label = "Main Bottom";
                        main_bottom->sizing_w = { .basis = BT_BASIS_AUTO, .grow = 1.f, .shrink = 1.f };
                        main_bottom->sizing_h = {
                            .basis = BT_BASIS_AUTO, .min_max = { 100, 0 },
                                 .grow = 1.f, .shrink = 1.f
                        };
                        main_bottom->userdata = &nodes[ENode_MB];
                        bt_end_layout_element(&layout_setup_ctx);
                    }

                    bt_end_layout_element(&layout_setup_ctx);
                }

                bt_splitter(&layout_setup_ctx, &nodes[ENode_Splitter_C_R].e, 6, 4);

                if(BtLayoutElementDesc * right = bt_begin_layout_element(&layout_setup_ctx, &nodes[ENode_R].e))
                {
                    nodes[ENode_R].label = "Right";
                    right->sizing_w      = {
                        .basis = BT_BASIS_AUTO, .min_max = { 300, 0 },
                             .grow = 2.f, .shrink = 1.f
                    };
                    right->sizing_h = {
                        .basis = BT_BASIS_AUTO, .min_max = { 100, 0 },
                             .grow = 1.f, .shrink = 1.f
                    };
                    right->userdata = &nodes[ENode_R];
                    bt_end_layout_element(&layout_setup_ctx);
                }

                bt_end_layout_element(&layout_setup_ctx);
            } // ELayoutElement_LCR

            bt_splitter(&layout_setup_ctx, &nodes[ENode_Splitter_LCR_B].e, 2, 4);

            if(BtLayoutElementDesc * bottom = bt_begin_layout_element(&layout_setup_ctx, &nodes[ENode_B].e))
            {
                nodes[ENode_B].label = "Bottom";
                bottom->sizing_w     = {
                    .basis = BT_BASIS_AUTO, .min_max = { 150, 0 },
                         .grow = 2.f, .shrink = 1.f
                };
                bottom->sizing_h = {
                    .basis = BT_BASIS_AUTO, .min_max = { 100, 0 },
                         .grow = 1.f, .shrink = 1.f
                };
                bottom->userdata = &nodes[ENode_B];
                bt_end_layout_element(&layout_setup_ctx);
            }

            bt_end_layout_element(&layout_setup_ctx);
        }

        bt_end_layout(&layout_setup_ctx);

        sb_layout_initialized = true;
    }

    if(ImGui::Begin(s_debug_infos_window_name))
    {
        ImGui::Spacing();
        if(ImGui::Button("Reset layout"))
            sb_layout_initialized = false;
    }
    ImGui::End();

    BtLayoutElement * root = &nodes[ENode_Root].e;

    BtLayoutBuildContext layout_build_ctx = {};
    bt_compute_layout(&layout_config, &layout_build_ctx, root, root_element_x, root_element_y, root_element_w, root_element_h);

    const BtMouseInputs mouse_inputs = {
        .pos_x    = ImGui::GetIO().MousePos.x,
        .pos_y    = ImGui::GetIO().MousePos.y,
        .delta_x  = ImGui::GetIO().MouseDelta.x,
        .delta_y  = ImGui::GetIO().MouseDelta.y,
        .pressed  = ImGui::IsMouseClicked(ImGuiMouseButton_Left),
        .held     = ImGui::IsMouseDown(ImGuiMouseButton_Left),
        .released = ImGui::IsMouseReleased(ImGuiMouseButton_Left),
    };

    // Note: must be persistent
    static BtSplitterState s_splitter_state;

    /*const bool b_splitter_resized = */ bt_process_splitter_interactions(&layout_config, &layout_build_ctx, &s_splitter_state, root, &mouse_inputs);

    const bool b_splitter_active = s_splitter_state.active_splitter;// && s_splitter_state.dragged;

    ImGuiWindowFlags window_flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
    if(b_splitter_active)
        window_flags |= ImGuiWindowFlags_NoMouseInputs | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize;

    ImGui::SetNextWindowPos(ImVec2(50, 50), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(1280, 860), ImGuiCond_FirstUseEver);
    if(ImGui::Begin(window_name, nullptr, window_flags))
    {
        ImGui_RenderLayout(root, &layout_config, &s_splitter_state);
    }
    ImGui::End();

    if(ImGui::Begin(s_debug_infos_window_name))
    {
        ImGui::Spacing();
        ImGui::CollapsingHeader("Splitter state", ImGuiTreeNodeFlags_Leaf);
        ImGui::Text("Active splitter: 0x%p", s_splitter_state.active_splitter);
        ImGui::Text("Dragged: %d", s_splitter_state.dragged);
        ImGui::Text("Hovered: %d", s_splitter_state.hovered);
    }
    ImGui::End();
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int nCmdShow)
{
    // Make process DPI aware and obtain main monitor scale
    ImGui_ImplWin32_EnableDpiAwareness();
    float main_scale = ImGui_ImplWin32_GetDpiScaleForMonitor(::MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY));

    // Create application window
    WNDCLASSEX wc = {
        sizeof(WNDCLASSEX), // cbSize
        CS_CLASSDC, // style
        WndProc, // lpfnWndProc
        0L, // cbClsExtra
        0L, // cbWndExtra
        GetModuleHandle(nullptr), // hInstance
        nullptr, // hIcon
        nullptr, // hCursor
        nullptr, // hbrBackground
        nullptr, // lpszMenuName
        _T("ImBento"), // lpszClassName
        nullptr // hIconSm
    };
    RegisterClassEx(&wc);

    HWND hwnd = CreateWindowEx(
        0,                        // Extended Window Style
        wc.lpszClassName,         // Window class name
        _T("ImBento"),            // Window's Title
        WS_OVERLAPPEDWINDOW,      // Window style
        CW_USEDEFAULT,            // Initial x position
        CW_USEDEFAULT,            // Initial y position
        (int)(1920 * main_scale), // Width
        (int)(1080 * main_scale), // Height
        nullptr,                  // Parent window handle
        nullptr,                  // Window menu handle
        wc.hInstance,             // Program instance handle
        nullptr                   // User data
    );

    // Initialize Direct3D
    if(!CreateDeviceD3D(hwnd))
    {
        CleanupDeviceD3D();
        ::UnregisterClassW(wc.lpszClassName, wc.hInstance);
        return 1;
    }

    // Show the window
    ::ShowWindow(hwnd, nCmdShow);
    ::UpdateWindow(hwnd);

    // Setup Dear ImGui context
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO & io    = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;  // Enable Keyboard Controls
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;      // Enable Docking
    // io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable; // Optional: multiple viewports

    // Setup Dear ImGui style
    SetupImGuiStyle();

    // Setup scaling
    ImGuiStyle & style = ImGui::GetStyle();
    style.ScaleAllSizes(
        main_scale
    );        // Bake a fixed style scale. (until we have a solution for dynamic style scaling, changing this requires resetting Style + calling this again)
    style.FontScaleDpi =
        main_scale; // Set initial font scale. (in docking branch: using io.ConfigDpiScaleFonts=true automatically overrides this for every window depending on the current monitor)

    // Setup Platform/Renderer backends
    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);

    // Main loop
    bool done = false;
    while(!done)
    {
        // Poll and handle messages (inputs, window resize, etc.)
        // See the WndProc() function below for our to dispatch events to the Win32 backend.
        MSG msg;
        while(::PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE))
        {
            ::TranslateMessage(&msg);
            ::DispatchMessage(&msg);
            if(msg.message == WM_QUIT)
                done = true;
        }
        if(done)
            break;

        // Handle window being minimized or screen locked
        if(g_SwapChainOccluded && g_pSwapChain->Present(0, DXGI_PRESENT_TEST) == DXGI_STATUS_OCCLUDED)
        {
            ::Sleep(10);
            continue;
        }
        g_SwapChainOccluded = false;

        // Handle window resize (we don't resize directly in the WM_SIZE handler)
        if(g_ResizeWidth != 0 && g_ResizeHeight != 0)
        {
            CleanupRenderTarget();
            g_pSwapChain->ResizeBuffers(0, g_ResizeWidth, g_ResizeHeight, DXGI_FORMAT_UNKNOWN, 0);
            g_ResizeWidth = g_ResizeHeight = 0;
            CreateRenderTarget();
        }

        // Start the Dear ImGui frame
        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        ShowImBentoDemo();

        // Rendering
        ImGui::Render();
        const float clear_color[4] = { 0.1f, 0.1f, 0.1f, 1.0f };
        g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, nullptr);
        g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, clear_color);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

        // Present
        HRESULT hr = g_pSwapChain->Present(1, 0); // Present with vsync
        // HRESULT hr = g_pSwapChain->Present(0, 0); // Present without vsync
        g_SwapChainOccluded = (hr == DXGI_STATUS_OCCLUDED);
    }

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    CleanupDeviceD3D();

    DestroyWindow(hwnd);
    UnregisterClass(wc.lpszClassName, wc.hInstance);

    return 0;
}

bool CreateDeviceD3D(HWND hWnd)
{
    DXGI_SWAP_CHAIN_DESC sd;
    ZeroMemory(&sd, sizeof(sd));
    sd.BufferCount                        = 2;
    sd.BufferDesc.Width                   = 0;
    sd.BufferDesc.Height                  = 0;
    sd.BufferDesc.Format                  = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator   = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags                              = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage                        = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow                       = hWnd;
    sd.SampleDesc.Count                   = 1;
    sd.SampleDesc.Quality                 = 0;
    sd.Windowed                           = TRUE;
    sd.SwapEffect                         = DXGI_SWAP_EFFECT_FLIP_DISCARD;

    UINT createDeviceFlags = 0;

    #if defined(_DEBUG)
    createDeviceFlags |= D3D11_CREATE_DEVICE_DEBUG;
    #endif

    D3D_FEATURE_LEVEL       featureLevel;
    const D3D_FEATURE_LEVEL featureLevelArray[2] = {
        D3D_FEATURE_LEVEL_11_0,
        D3D_FEATURE_LEVEL_10_0,
    };
    HRESULT res = D3D11CreateDeviceAndSwapChain(
        nullptr,
        D3D_DRIVER_TYPE_HARDWARE,
        nullptr,
        createDeviceFlags,
        featureLevelArray,
        2,
        D3D11_SDK_VERSION,
        &sd,
        &g_pSwapChain,
        &g_pd3dDevice,
        &featureLevel,
        &g_pd3dDeviceContext
    );
    if(res == DXGI_ERROR_UNSUPPORTED) // Try high-performance WARP software driver if hardware is not available.
        res = D3D11CreateDeviceAndSwapChain(
            nullptr,
            D3D_DRIVER_TYPE_WARP,
            nullptr,
            createDeviceFlags,
            featureLevelArray,
            2,
            D3D11_SDK_VERSION,
            &sd,
            &g_pSwapChain,
            &g_pd3dDevice,
            &featureLevel,
            &g_pd3dDeviceContext
        );
    if(res != S_OK)
        return false;

    CreateRenderTarget();
    return true;
}

void CleanupDeviceD3D()
{
    CleanupRenderTarget();
    if(g_pSwapChain)
    {
        g_pSwapChain->Release();
        g_pSwapChain = nullptr;
    }
    if(g_pd3dDeviceContext)
    {
        g_pd3dDeviceContext->Release();
        g_pd3dDeviceContext = nullptr;
    }
    if(g_pd3dDevice)
    {
        g_pd3dDevice->Release();
        g_pd3dDevice = nullptr;
    }
}

void CreateRenderTarget()
{
    ID3D11Texture2D * pBackBuffer;
    g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
    g_pd3dDevice->CreateRenderTargetView(pBackBuffer, nullptr, &g_mainRenderTargetView);
    pBackBuffer->Release();
}

void CleanupRenderTarget()
{
    if(g_mainRenderTargetView)
    {
        g_mainRenderTargetView->Release();
        g_mainRenderTargetView = nullptr;
    }
}

// Forward declare message handler from imgui_impl_win32.cpp
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

// Win32 message handler
// You can read the io.WantCaptureMouse, io.WantCaptureKeyboard flags to tell if dear imgui wants to use your inputs.
// - When io.WantCaptureMouse is true, do not dispatch mouse input data to your main application, or clear/overwrite your copy of the mouse data.
// - When io.WantCaptureKeyboard is true, do not dispatch keyboard input data to your main application, or clear/overwrite your copy of the keyboard data.
// Generally you may always pass all inputs to dear imgui, and hide them from your application based on those two flags.
LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if(ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
        return true;

    switch(msg)
    {
        case WM_SIZE:
            if(wParam == SIZE_MINIMIZED)
                return 0;
            g_ResizeWidth  = (UINT)LOWORD(lParam); // Queue resize
            g_ResizeHeight = (UINT)HIWORD(lParam);
            return 0;
        case WM_SYSCOMMAND:
            if((wParam & 0xfff0) == SC_KEYMENU) // Disable ALT application menu
                return 0;
            break;
        case WM_DESTROY: ::PostQuitMessage(0); return 0;
    }
    return ::DefWindowProcW(hWnd, msg, wParam, lParam);
}

static void SetupImGuiStyle()
{
    ImVec4 * colors                        = ImGui::GetStyle().Colors;
    colors[ImGuiCol_Text]                  = ImVec4(0.82f, 0.82f, 0.82f, 1.00f);
    colors[ImGuiCol_TextDisabled]          = ImVec4(0.42f, 0.42f, 0.42f, 1.00f);
    colors[ImGuiCol_WindowBg]              = ImVec4(0.12f, 0.12f, 0.12f, 1.00f);
    colors[ImGuiCol_ChildBg]               = ImVec4(0.12f, 0.12f, 0.12f, 1.00f);
    colors[ImGuiCol_PopupBg]               = ImVec4(0.12f, 0.12f, 0.12f, 0.80f);
    colors[ImGuiCol_Border]                = ImVec4(0.20f, 0.20f, 0.20f, 1.00f);
    colors[ImGuiCol_BorderShadow]          = ImVec4(0.20f, 0.20f, 0.20f, 1.00f);
    colors[ImGuiCol_FrameBg]               = ImVec4(0.09f, 0.09f, 0.09f, 1.00f);
    colors[ImGuiCol_FrameBgHovered]        = ImVec4(0.20f, 0.22f, 0.24f, 1.00f);
    colors[ImGuiCol_FrameBgActive]         = ImVec4(0.11f, 0.11f, 0.11f, 1.00f);
    colors[ImGuiCol_TitleBg]               = ImVec4(0.12f, 0.12f, 0.12f, 1.00f);
    colors[ImGuiCol_TitleBgActive]         = ImVec4(0.11f, 0.11f, 0.11f, 1.00f);
    colors[ImGuiCol_TitleBgCollapsed]      = ImVec4(0.10f, 0.10f, 0.10f, 1.00f);
    colors[ImGuiCol_MenuBarBg]             = ImVec4(0.07f, 0.07f, 0.07f, 1.00f);
    colors[ImGuiCol_ScrollbarBg]           = ImVec4(0.11f, 0.11f, 0.11f, 1.00f);
    colors[ImGuiCol_ScrollbarGrab]         = ImVec4(0.22f, 0.22f, 0.22f, 1.00f);
    colors[ImGuiCol_ScrollbarGrabHovered]  = ImVec4(0.29f, 0.29f, 0.29f, 1.00f);
    colors[ImGuiCol_ScrollbarGrabActive]   = ImVec4(0.35f, 0.35f, 0.35f, 1.00f);
    colors[ImGuiCol_CheckMark]             = ImVec4(0.12f, 0.47f, 0.71f, 1.00f);
    colors[ImGuiCol_SliderGrab]            = ImVec4(0.13f, 0.47f, 0.71f, 1.00f);
    colors[ImGuiCol_SliderGrabActive]      = ImVec4(0.13f, 0.51f, 0.76f, 1.00f);
    colors[ImGuiCol_Button]                = ImVec4(0.22f, 0.22f, 0.22f, 1.00f);
    colors[ImGuiCol_ButtonHovered]         = ImVec4(0.25f, 0.44f, 0.57f, 1.00f);
    colors[ImGuiCol_ButtonActive]          = ImVec4(0.13f, 0.51f, 0.76f, 1.00f);
    colors[ImGuiCol_Header]                = ImVec4(0.18f, 0.20f, 0.22f, 1.00f);
    colors[ImGuiCol_HeaderHovered]         = ImVec4(0.25f, 0.44f, 0.57f, 1.00f);
    colors[ImGuiCol_HeaderActive]          = ImVec4(0.13f, 0.51f, 0.76f, 1.00f);
    colors[ImGuiCol_Separator]             = ImVec4(0.11f, 0.11f, 0.11f, 1.00f);
    colors[ImGuiCol_SeparatorHovered]      = ImVec4(0.25f, 0.44f, 0.57f, 1.00f);
    colors[ImGuiCol_SeparatorActive]       = ImVec4(0.13f, 0.51f, 0.76f, 1.00f);
    colors[ImGuiCol_ResizeGrip]            = ImVec4(0.11f, 0.11f, 0.11f, 1.00f);
    colors[ImGuiCol_ResizeGripHovered]     = ImVec4(0.25f, 0.44f, 0.57f, 1.00f);
    colors[ImGuiCol_ResizeGripActive]      = ImVec4(0.13f, 0.51f, 0.76f, 1.00f);
    colors[ImGuiCol_Tab]                   = ImVec4(0.12f, 0.12f, 0.12f, 1.00f);
    colors[ImGuiCol_TabHovered]            = ImVec4(0.25f, 0.44f, 0.57f, 1.00f);
    colors[ImGuiCol_TabActive]             = ImVec4(0.15f, 0.15f, 0.15f, 1.00f);
    colors[ImGuiCol_TabUnfocused]          = ImVec4(0.12f, 0.12f, 0.12f, 1.00f);
    colors[ImGuiCol_TabUnfocusedActive]    = ImVec4(0.15f, 0.15f, 0.15f, 1.00f);
    colors[ImGuiCol_DockingPreview]        = ImVec4(0.19f, 0.53f, 0.78f, 0.22f);
    colors[ImGuiCol_DockingEmptyBg]        = ImVec4(0.00f, 0.00f, 0.00f, 1.00f);
    colors[ImGuiCol_PlotLines]             = ImVec4(0.61f, 0.61f, 0.61f, 1.00f);
    colors[ImGuiCol_PlotLinesHovered]      = ImVec4(1.00f, 0.43f, 0.35f, 1.00f);
    colors[ImGuiCol_PlotHistogram]         = ImVec4(0.90f, 0.70f, 0.00f, 1.00f);
    colors[ImGuiCol_PlotHistogramHovered]  = ImVec4(1.00f, 0.60f, 0.00f, 1.00f);
    colors[ImGuiCol_TableHeaderBg]         = ImVec4(0.09f, 0.09f, 0.09f, 1.00f);
    colors[ImGuiCol_TableBorderStrong]     = ImVec4(0.16f, 0.16f, 0.16f, 1.00f);
    colors[ImGuiCol_TableBorderLight]      = ImVec4(0.16f, 0.16f, 0.16f, 1.00f);
    colors[ImGuiCol_TableRowBg]            = ImVec4(0.11f, 0.11f, 0.11f, 1.00f);
    colors[ImGuiCol_TableRowBgAlt]         = ImVec4(0.12f, 0.12f, 0.12f, 1.00f);
    colors[ImGuiCol_TextSelectedBg]        = ImVec4(0.19f, 0.53f, 0.78f, 1.00f);
    colors[ImGuiCol_DragDropTarget]        = ImVec4(0.00f, 0.44f, 0.88f, 1.00f);
    colors[ImGuiCol_NavHighlight]          = ImVec4(0.00f, 0.44f, 0.88f, 1.00f);
    colors[ImGuiCol_NavWindowingHighlight] = ImVec4(1.00f, 1.00f, 1.00f, 0.70f);
    colors[ImGuiCol_NavWindowingDimBg]     = ImVec4(0.80f, 0.80f, 0.80f, 0.20f);
    colors[ImGuiCol_ModalWindowDimBg]      = ImVec4(0.20f, 0.20f, 0.20f, 0.35f);

    ImGuiStyle & style             = ImGui::GetStyle();
    style.WindowRounding           = 4.f;
    style.ChildRounding            = 2.f;
    style.FrameRounding            = 3.f;
    style.PopupRounding            = 2.f;
    style.ScrollbarRounding        = 9.f;
    style.GrabRounding             = 2.f;
    style.TabRounding              = 4.f;
    style.TabBorderSize            = 0.f;
    style.FrameBorderSize          = 0.f;
    style.WindowBorderSize         = 1.f;
    style.PopupBorderSize          = 1.f;
    style.WindowMenuButtonPosition = ImGuiDir_Right;
    style.WindowTitleAlign.x       = 0.5f;
}
