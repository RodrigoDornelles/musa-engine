#include <kos.h>

#include <cstdint>

KOS_INIT_FLAGS(INIT_DEFAULT);

namespace {

void submit(float x, float y, std::uint32_t color, std::uint32_t flags) {
    pvr_vertex_t vertex{};
    vertex.flags = flags;
    vertex.x = x;
    vertex.y = y;
    vertex.z = 1.0f;
    vertex.argb = color;
    pvr_prim(&vertex, sizeof vertex);
}

}

int main() {
    pvr_init_defaults();

    pvr_poly_cxt_t context;
    pvr_poly_hdr_t header;
    pvr_poly_cxt_col(&context, PVR_LIST_OP_POLY);
    pvr_poly_compile(&header, &context);

    for (;;) {
        pvr_wait_ready();
        pvr_scene_begin();
        pvr_list_begin(PVR_LIST_OP_POLY);
        pvr_prim(&header, sizeof header);
        submit(320.0f, 80.0f, 0xffff0000u, PVR_CMD_VERTEX);
        submit(520.0f, 400.0f, 0xff0000ffu, PVR_CMD_VERTEX);
        submit(120.0f, 400.0f, 0xff00ff00u, PVR_CMD_VERTEX_EOL);
        pvr_list_finish();
        pvr_scene_finish();
    }
}
