/* collision_check on one rolled box: which shallow penetrations (by ball x) register as a hit. */
#include "collision.h"
#include <stdio.h>
#include <math.h>
int main(void) {
    double roll_deg = 8.0, th = roll_deg * M_PI / 180;
    angle_t roll = (angle_t)(int16_t)lround(roll_deg / 360.0 * 65536.0);
    int hh = 8, hd = 6, hw = 15;
    double cx = -hh * sin(th), cy = 10 + hh * cos(th);
    Collider tile = {.type = RECTANGLE, .shape.rectangle = {PX_TO_FP(hw), PX_TO_FP(hh), PX_TO_FP(hd)}};
    Collider ball = {.type = SPHERE, .shape.sphere = {PX_TO_FP(3)}};
    Vector3 tpos = {(int16_t)lround(cx * 64), (int16_t)lround(cy * 64), 0};
    for (double bx = -12; bx <= 14; bx += 2) {
        double surf = 10 + bx * tan(th);
        for (double pen = 0.5; pen <= 2.51; pen += 1.0) {
            Vector3 bp = {(int16_t)lround(bx * 64), (int16_t)lround((surf - 3 / cos(th) + pen) * 64), 0};
            ContactInfo c = collision_check(&ball, bp, 0, &tile, tpos, roll);
            printf("bx=%5.1f pen=%.1f -> hit=%d unk=%d delta=(%.2f,%.2f,%.2f)\n", bx, pen, c.hit, c.unknown_delta, c.delta.x / 64.0, c.delta.y / 64.0, c.delta.z / 64.0);
        }
    }
}
