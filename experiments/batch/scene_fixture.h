static void prepare_scene(unsigned enemies, unsigned frame)
{
    for (unsigned i = 0; i < MAX_ZOMBIES; ++i) {
        zombie_alive[i] = i < enemies;
        zx[i] = 25 + (i*43 + frame) % 270;
        zy[i] = 55 + (i*37 + frame*2) % 155;
    }
    for (unsigned i = 0; i < MAX_BULLETS; ++i) {
        bullet_alive[i] = i < enemies / 2;
        bx[i] = 70 + (i*37 + frame*3) % 180;
        by[i] = 60 + (i*35) % 130;
        bdx[i] = 1;
        bdy[i] = 0;
    }
    last_hit = getTime() - 5000;
    ammo = MAGAZINE_SIZE - (frame % MAGAZINE_SIZE);
}
