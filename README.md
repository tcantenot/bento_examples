# Bento examples

Some code examples using the [Bento](https://github.com/tcantenot/bento) library.

## CMake

Generate solution for Windows with Visual Studio 2022

```
cmake -B build -G "Visual Studio 17 2022"
```

Build

```
cmake -B build
cmake --build build --config Release
```

## Examples

### 2-panel layout example

2-panel layout: see `two_panel_layout.c`.

```cpp
/*
 *   +-----------+-------------------------------+
 *   |           |                               |
 *   |  Sidebar  |            Main               |
 *   |  200 px   |        (fills rest)           |
 *   |           |                               |
 *   +-----------+-------------------------------+
 */

BtLayoutSetupContext setup = { 0 };
bt_begin_layout(&setup);

BtLayoutElement * root = &nodes[ENode_Root];
if(bt_begin_layout_element(&setup, root))
{
    root->desc.layout_dir = BT_LAYOUT_DIR_LEFT_TO_RIGHT;
    root->desc.padding = BT_LITERAL(BtPadding, .l = 2, .r = 2, .b = 2, .t = 2);
    root->desc.child_gap = 4;

    BtLayoutElement * sidebar = &nodes[ENode_Sidebar];
    if(bt_begin_layout_element(&setup, sidebar))
    {
        sidebar->desc.sizing_w = BT_LITERAL(BtAxisSizing,
            .basis   = BT_BASIS_FIXED,
            .value   = { .fixed = 200.f },
            .min_max = { 80.f, 400.f },
            .shrink  = 1.f
        );
        sidebar->desc.sizing_h = BT_LITERAL(BtAxisSizing, .basis = BT_BASIS_AUTO, .grow = 1.f, .shrink = 1.f);
        bt_end_layout_element(&setup);
    }

    BtLayoutElement * main_panel = &nodes[ENode_Main];
    if(bt_begin_layout_element(&setup, main_panel))
    {
        main_panel->desc.sizing_w = BT_LITERAL(BtAxisSizing, .basis = BT_BASIS_AUTO, .grow = 1.f, .shrink = 1.f);
        main_panel->desc.sizing_h = BT_LITERAL(BtAxisSizing, .basis = BT_BASIS_AUTO, .grow = 1.f, .shrink = 1.f);
        bt_end_layout_element(&setup);
    }

    bt_end_layout_element(&setup); // root
}

bt_end_layout(&setup);
```

### 3-panel layout with splitter example

3-panel layout with splitter: see `three_panel_layout_with_splitter.c`.

```cpp
/*
 * +-----------+-+-------------------------------+
 * |           | |                               |
 * |  Sidebar  |S|            Main               |
 * |  200 px   | |        (fills rest)           |
 * |           | |                               |
 * +-----------+-+-------------------------------+
 */

BtLayoutSetupContext setup = { 0 };
bt_begin_layout(&setup);

BtLayoutElement * root = &nodes[ENode_Root];
if(bt_begin_layout_element(&setup, root))
{
    root->desc.layout_dir = BT_LAYOUT_DIR_LEFT_TO_RIGHT;
    root->desc.padding = BT_LITERAL(BtPadding, .l = 2, .r = 2, .b = 2, .t = 2);
    root->desc.child_gap = 4;

    BtLayoutElement * sidebar = &nodes[ENode_Sidebar];
    if(bt_begin_layout_element(&setup, sidebar))
    {
        sidebar->desc.sizing_w = BT_LITERAL(BtAxisSizing,
            .basis   = BT_BASIS_FIXED,
            .value   = { .fixed = 200.f },
            .min_max = { 80.f, 400.f },
            .shrink  = 1.f
        );
        sidebar->desc.sizing_h = BT_LITERAL(BtAxisSizing, .basis = BT_BASIS_AUTO, .grow = 1.f, .shrink = 1.f);
        bt_end_layout_element(&setup);
    }

    bt_splitter(&setup, &nodes[ENode_Splitter], 2.f, 4); // 2 px wide, 4 px hit-area padding per side

    BtLayoutElement * main_panel = &nodes[ENode_Main];
    if(bt_begin_layout_element(&setup, main_panel))
    {
        main_panel->desc.sizing_w = BT_LITERAL(BtAxisSizing, .basis = BT_BASIS_AUTO, .grow = 1.f, .shrink = 1.f);
        main_panel->desc.sizing_h = BT_LITERAL(BtAxisSizing, .basis = BT_BASIS_AUTO, .grow = 1.f, .shrink = 1.f);
        bt_end_layout_element(&setup);
    }

    bt_end_layout_element(&setup); // root
}

bt_end_layout(&setup);
```

### ImBento

Demo with Bento + Dear ImGui: see `im_bento.cpp`.

```cpp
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

BtLayoutSetupContext layout_setup_ctx = { };
bt_begin_layout(&layout_setup_ctx);

if(BtLayoutElementDesc * root = bt_begin_layout_element(&layout_setup_ctx, &nodes[ENode_Root].e))
{
    nodes[ENode_Root].label = "Root";
    root->layout_dir = BT_LAYOUT_DIR_TOP_TO_BOTTOM;
    root->padding = { 10, 10, 10, 10 };
    root->child_gap = 2;
    root->userdata = &nodes[ENode_Root];

    if(BtLayoutElementDesc * top = bt_begin_layout_element(&layout_setup_ctx, &nodes[ENode_T].e))
    {
        nodes[ENode_T].label = "Top";
        top->sizing_w = { .basis = BT_BASIS_AUTO, .min_max = { 150, 0 }, .grow = 2.f, .shrink = 1.f };
        top->sizing_h = { .basis = BT_BASIS_PERCENT, .value = { .percent = 0.15f }, .min_max = { 150, 200 }, .grow = 1.f, .shrink = 1.f };
        top->userdata = &nodes[ENode_T];
        bt_end_layout_element(&layout_setup_ctx);
    }

    bt_splitter(&layout_setup_ctx, &nodes[ENode_Splitter_T_LCR].e, 2, 15);

    if(BtLayoutElementDesc * lcr = bt_begin_layout_element(&layout_setup_ctx, &nodes[ENode_LCR].e))
    {
        nodes[ENode_LCR].label = "LCR";
        lcr->layout_dir = BT_LAYOUT_DIR_LEFT_TO_RIGHT;
        lcr->sizing_w = { .basis = BT_BASIS_AUTO, .grow = 1.f, .shrink = 1.f };
        lcr->sizing_h = { .basis = BT_BASIS_PERCENT, .value = { .percent = 0.6f }, .grow = 1.f, .shrink = 1.f };
        lcr->userdata = &nodes[ENode_LCR];

        if(BtLayoutElementDesc * left = bt_begin_layout_element(&layout_setup_ctx, &nodes[ENode_L].e))
        {
            nodes[ENode_L].label = "Left";
            left->sizing_w = { .basis = BT_BASIS_AUTO, .min_max = { 150, 0 }, .grow = 2.f, .shrink = 2.f };
            left->sizing_h = { .basis = BT_BASIS_AUTO, .min_max = { 100, 0 }, .grow = 1.f, .shrink = 1.f };
            left->userdata = &nodes[ENode_L];
            bt_end_layout_element(&layout_setup_ctx);
        }

        bt_splitter(&layout_setup_ctx, &nodes[ENode_Splitter_L_C].e, 2, 4);

        if(BtLayoutElementDesc * center = bt_begin_layout_element(&layout_setup_ctx, &nodes[ENode_C].e))
        {
            nodes[ENode_C].label = "Center";
            center->layout_dir = BT_LAYOUT_DIR_TOP_TO_BOTTOM;
            center->sizing_w = { .basis = BT_BASIS_PERCENT, .value = { .percent = 0.55f }, .min_max = { 150, 0 }, .grow = 3.f, .shrink = 1.f };
            center->sizing_h = { .basis = BT_BASIS_AUTO, .grow = 1.f, .shrink = 1.f };
            center->userdata = &nodes[ENode_C];

            if(BtLayoutElementDesc * main_panel = bt_begin_layout_element(&layout_setup_ctx, &nodes[ENode_M].e))
            {
                nodes[ENode_M].label = "Main";
                main_panel->sizing_w = { .basis = BT_BASIS_AUTO, .grow = 1.f, .shrink = 1.f };
                main_panel->sizing_h = { .basis = BT_BASIS_PERCENT, .value = { .percent = 0.7f }, .min_max = { 200, 0 }, .grow = 1.f, .shrink = 1.f };
                main_panel->userdata = &nodes[ENode_M];
                bt_end_layout_element(&layout_setup_ctx);
            }

            bt_splitter(&layout_setup_ctx, &nodes[ENode_Splitter_M_MB].e, 2, 4);

            if(BtLayoutElementDesc * main_bottom = bt_begin_layout_element(&layout_setup_ctx, &nodes[ENode_MB].e))
            {
                nodes[ENode_MB].label = "Main Bottom";
                main_bottom->sizing_w = { .basis = BT_BASIS_AUTO, .grow = 1.f, .shrink = 1.f };
                main_bottom->sizing_h = { .basis = BT_BASIS_AUTO, .min_max = { 100, 0 }, .grow = 1.f, .shrink = 1.f };
                main_bottom->userdata = &nodes[ENode_MB];
                bt_end_layout_element(&layout_setup_ctx);
            }

            bt_end_layout_element(&layout_setup_ctx);
        }

        bt_splitter(&layout_setup_ctx, &nodes[ENode_Splitter_C_R].e, 6, 4);

        if(BtLayoutElementDesc * right = bt_begin_layout_element(&layout_setup_ctx, &nodes[ENode_R].e))
        {
            nodes[ENode_R].label = "Right";
            right->sizing_w = { .basis = BT_BASIS_AUTO, .min_max = { 300, 0 }, .grow = 2.f, .shrink = 1.f };
            right->sizing_h = { .basis = BT_BASIS_AUTO, .min_max = { 100, 0 }, .grow = 1.f, .shrink = 1.f };
            right->userdata = &nodes[ENode_R];
            bt_end_layout_element(&layout_setup_ctx);
        }

        bt_end_layout_element(&layout_setup_ctx);
    } // ELayoutElement_LCR

    bt_splitter(&layout_setup_ctx, &nodes[ENode_Splitter_LCR_B].e, 2, 4);

    if(BtLayoutElementDesc * bottom = bt_begin_layout_element(&layout_setup_ctx, &nodes[ENode_B].e))
    {
        nodes[ENode_B].label = "Bottom";
        bottom->sizing_w = { .basis = BT_BASIS_AUTO, .min_max = { 150, 0 }, .grow = 2.f, .shrink = 1.f };
        bottom->sizing_h = { .basis = BT_BASIS_AUTO, .min_max = { 100, 0 }, .grow = 1.f, .shrink = 1.f };
        bottom->userdata = &nodes[ENode_B];
        bt_end_layout_element(&layout_setup_ctx);
    }

    bt_end_layout_element(&layout_setup_ctx);
}

bt_end_layout(&layout_setup_ctx);
```

![ImBento](res/im_bento_demo.png "ImBento")