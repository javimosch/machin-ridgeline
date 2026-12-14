// How much of vacille survives outside Godot: stand on flat ground, then a chest push from 8 directions.
// vacille's own figure in Godot (recover.py): all stay up to 28 N.s, 36 of 40 stay up overall.
#include "../src/pilot/pilot.cpp"
int main(int argc, char **argv) {
    RegisterDefaultAllocator(); Factory::sInstance = new Factory(); RegisterTypes();
    static float flat[PL_PATCH * PL_PATCH] = {};
    for (int fit = 0; fit < 2; fit++) {
        Model model; vac::Skin skin;
        if (fit) { model.load("models/pilot.skin"); skin.setup(model.bones, B(), nullptr, true); }
        printf("%s body:", fit ? "pilot's" : "default");
        for (float push : { 40.0f, 55.0f, 80.0f, 140.0f }) {
            int up = 0, dirs = push == 0 ? 1 : 8;
            for (int d = 0; d < dirs; d++) {
                JoltWorld *w = new JoltWorld(); w->start(); w->set_ground(flat, 0, 0);
                vac::Character man;
                if (fit) man.rig = skin.rig;
                man.persist = false; man.flees = false; man.set_ground_height(0);
                man.create(w, V(0, 0, 0));
                bool fell = false;
                for (int i = 0; i < 120 * 7; i++) {
                    float a = d * (float)Math_PI / 4;
                    if (i == 240 && push > 0) man.hit(vac::CHEST, V(sinf(a) * push, 0, cosf(a) * push), V(), 0, 0, 0, 1);
                    man.tick(DT); w->sys.Update(DT, 1, w->temp, w->jobs);
                    fell = fell || man.status().fallen;
                }
                up += !fell;
                delete w;
            }
            printf("  %.0f N.s %d/%d", push, up, dirs);
        }
        printf("\n");
    }
}
