/*
 * Updates (android_update.c, Updater.java): the app's newer releases on
 * GitHub, offered at start and from OPTIONS > SYSTEM, downloaded and handed
 * to Android's installer. Java does the work; the bottom screen shows where
 * it is in a window over whatever is on show (3ds_bottom_update.inc) and
 * answers it with the player's choice.
 */
#ifndef ANDROID_UPDATE_H
#define ANDROID_UPDATE_H

#include <stdbool.h>
#include <stdint.h>

/* Where the update is: what the window shows (Updater.java's states). */
enum
{
    CTR_UPDATE_NONE,         /* no window */
    CTR_UPDATE_CHECKING,     /* asked from the options: looking */
    CTR_UPDATE_OFFER,        /* a newer version: YES downloads it, NO not */
    CTR_UPDATE_LATEST,       /* asked from the options: this is the newest */
    CTR_UPDATE_FAILED,       /* something went wrong (detail: CTR_UPDATE_FAIL_*) */
    CTR_UPDATE_DOWNLOADING,  /* done of total bytes; CANCEL stops it */
    CTR_UPDATE_INSTALLING,   /* Android's installer asks the player */
};

enum
{
    CTR_UPDATE_FAIL_NETWORK,    /* GitHub could not be reached */
    CTR_UPDATE_FAIL_DOWNLOAD,   /* the download broke off or did not match */
    CTR_UPDATE_FAIL_INSTALL,    /* the installer did not install it */
    CTR_UPDATE_FAIL_OTHER_APP,  /* the download is another app's (a development build) */
};

/* The window's answer: NO, CLOSE and CANCEL are all no. */
enum { CTR_UPDATE_CHOOSE_NO, CTR_UPDATE_CHOOSE_YES };

typedef struct
{
    int state, detail;
    int64_t done, total;     /* bytes, while downloading */
    char version[24];        /* the release's, "0.6.1.0" */
    char current[24];        /* this app's */
    uint32_t serial;         /* changes with anything above */
} CtrUpdateView;

/* What the window shows now; false with no window. */
bool CtrUpdate_Get(CtrUpdateView *view);
/* OPTIONS > SYSTEM > CHECK FOR UPDATES. */
void CtrUpdate_CheckNow(void);
/* The window's YES or no. */
void CtrUpdate_Choose(int choice);
/* android_video.c: a picture in the bottom screen's place, or NULL. */
void AndroidVideo_BottomOverlay(const uint16_t *canvas);

#endif
