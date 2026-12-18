/*
 * The Fly cinematic's drawings (android_fly.c, 3ds_video.c's overlays.inc):
 * drawn into the target android_video.c has begun with AndroidC2D_Begin.
 */
#ifndef ANDROID_FLY_H
#define ANDROID_FLY_H

#include <stdbool.h>

/* Readies the sky scene for a flight that way (3ds_fly_sky.h): false and the
 * flight stays inside the cloud. `frames`: the pictures shown, its seed. */
bool AndroidFly_SceneLoad(float dirX, float dirZ, unsigned long frames);
void AndroidFly_SceneFree(void);
bool AndroidFly_SceneLoaded(void);
/* The scene's cries and thunder at its frame. */
void AndroidFly_Sounds(unsigned frame);
void AndroidFly_DrawWind(float strength);
void AndroidFly_DrawCloudCover(float amount);
void AndroidFly_DrawSky(unsigned frame);

#endif
