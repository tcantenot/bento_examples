#define BT_IMPLEMENTATION
#include "bento.h"

#include <stdio.h>
#include <stdbool.h>

/*
 * +-----------+-+-------------------------------+
 * |           | |                               |
 * |  Sidebar  |S|            Main               |
 * |  200 px   | |        (fills rest)           |
 * |           | |                               |
 * +-----------+-+-------------------------------+
 */

enum ENode
{
    ENode_Root,
    ENode_Sidebar,
    ENode_Splitter,
    ENode_Main,

    ENode_COUNT
};

int main(void)
{
    printf("Bento %s\n\n", BT_VERSION_STR);

    BtLayoutElement nodes[ENode_COUNT] = { 0 };
    BtLayoutConfig  config             = { 0 };
    bool            initialized        = false;

    // Setup layout (run once or when it changes)
    if(!initialized)
    {
        // Note: clearing the links is only needed when layout changes
        for(int i = 0; i < ENode_COUNT; i++)
            bt_clear_layout_element_links(&nodes[i]);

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

        initialized = true;
    }

    // Compute layout for an 800x600 canvas
    {
        BtLayoutBuildContext build = { 0 };
        bt_compute_layout(&config, &build, &nodes[ENode_Root], 0.f, 0.f, 800.f, 600.f);
    }

    // Print nodes
    const char * labels[] = { "Root    ", "Sidebar ", "Splitter", "Main    " };
    for(int i = 0; i < ENode_COUNT; i++)
    {
        BtLayoutElement * e = &nodes[i];
        printf("%s  { x: %3.0f,  y: %3.0f,  w: %3.0f,  h: %3.0f }\n", labels[i], e->x, e->y, e->w, e->h);
    }

    return 0;
}
