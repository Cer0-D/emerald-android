/* Part of 3ds_bottom_ui.c: the update's window (Android). */

/* ------------------------------------------------------------------------ */
/* Updates                                                                  */
/* ------------------------------------------------------------------------ */

/*
 * A newer release of the app (android_update.h, Updater.java): found as the
 * game starts or asked for in OPTIONS > SYSTEM, offered, downloaded and
 * handed to Android's installer. The window goes over whatever the bottom
 * screen shows, darkened under it, as a picture of its own in the screen's
 * place (AndroidVideo_BottomOverlay): the screen below keeps drawing as ever,
 * untouched, and is back as it was when the window goes. On a single screen
 * with its own menus it is alone in the middle, over the game or whatever menu
 * is up, darkened (CtrVideo_Popup), and takes the buttons only; without them
 * the bottom screen's window shows it (CtrBottom_PanelShown).
 *
 * Its buttons take taps, and LEFT / RIGHT, A and B; meanwhile the game sees
 * none (CtrBottom_FilterKeys), and the A or B that closes it is kept from
 * the game until let go (sSwallow). For its first moments it takes no
 * button, so an A pressed through the title screen does not answer it.
 */
#ifdef PLATFORM_ANDROID

#include "android_update.h"

#define UPD_W (320 - 2 * 16)
#define UPD_X ((W - UPD_W) / 2)
#define UPD_H 164
#define UPD_Y ((H - UPD_H) / 2)
#define UPD_TITLE_H 20
#define UPD_BUTTON_H 22
#define UPD_BUTTON_Y (UPD_Y + UPD_H - UPD_BUTTON_H - 8)
#define UPD_LINE_H 13
#define UPD_BAR_H 12
#define UPD_MARGIN 8        /* room round it for its shadow, as a picture of its own */
#define UPD_PIC_W (UPD_W + 2 * UPD_MARGIN)
#define UPD_PIC_H (UPD_H + 2 * UPD_MARGIN)
#define UPD_SETTLE 30       /* frames before its buttons take a press */

enum { UPD_BUTTON_NONE = -1, UPD_BUTTON_LEFT, UPD_BUTTON_RIGHT };

static u16 sUpdCanvas[W_MAX * H_MAX] __attribute__((aligned(32)));
static CtrUpdateView sUpd;
static u8 sUpdSel;           /* the marked button: UPD_BUTTON_LEFT or _RIGHT */
static s8 sUpdPress = UPD_BUTTON_NONE;
static u16 sUpdAge;          /* frames the window has been up */
static int sUpdLastState;
static u16 sUpdTouchX, sUpdTouchY;   /* where the finger was: a release has none */

/* Two buttons (YES and NO) for an offer; one (CANCEL, OK, CLOSE) else. */
static bool8 UpdTwoButtons(void)
{
    return sUpd.state == CTR_UPDATE_OFFER;
}

static void UpdButtonRect(u8 which, int *x, int *w)
{
    if (UpdTwoButtons())
    {
        *w = (UPD_W - 12 - 6) / 2;
        *x = which == UPD_BUTTON_LEFT ? UPD_X + 6 : UPD_X + UPD_W - 6 - *w;
    }
    else
    {
        *w = 120;
        *x = UPD_X + (UPD_W - *w) / 2;
    }
}

static const char *UpdButtonLabel(u8 which)
{
    switch (sUpd.state)
    {
    case CTR_UPDATE_OFFER:
        return which == UPD_BUTTON_LEFT ? CTR_TEXT("YES", "SÍ", "OUI", "SÌ", "SIM", "JA", "はい")
                                        : CTR_TEXT("NO", "NO", "NON", "NO", "NÃO", "NEIN", "いいえ");
    case CTR_UPDATE_CHECKING:
    case CTR_UPDATE_DOWNLOADING:
        return CTR_TEXT("CANCEL", "CANCELAR", "ANNULER", "ANNULLA", "CANCELAR", "ABBRECHEN", "やめる");
    case CTR_UPDATE_INSTALLING:
        return CTR_TEXT("CLOSE", "CERRAR", "FERMER", "CHIUDI", "FECHAR", "SCHLIESSEN", "とじる");
    default:
        return "OK";
    }
}

static void UpdButton(u8 which)
{
    int x, w, oy;
    bool8 held = sUpdPress == which;
    bool8 yes = UpdTwoButtons() && which == UPD_BUTTON_LEFT;
    Rgb colour = sUpd.state == CTR_UPDATE_OFFER ? (yes ? sEmerald : sCancelGrey)
               : sUpd.state == CTR_UPDATE_DOWNLOADING || sUpd.state == CTR_UPDATE_CHECKING ? sCancelGrey : sSlate;
    bool8 marked = UpdTwoButtons() ? sUpdSel == which : TRUE;

    UpdButtonRect(which, &x, &w);
    oy = PlateEx(x, UPD_BUTTON_Y, w, UPD_BUTTON_H, held ? sEmerald : colour,
                 held ? PLATE_STATE_PRESSED : marked ? PLATE_STATE_FOCUS : PLATE_STATE_NORMAL, 0, 30, 3, 0);
    TextIn(Ascii(UpdButtonLabel(which)), x, oy, w, UPD_BUTTON_H, &sSmall, 'c', STYLE_WHITE, 3);
}

static const char *UpdTitle(void)
{
    switch (sUpd.state)
    {
    case CTR_UPDATE_OFFER:
        return CTR_TEXT("UPDATE AVAILABLE", "ACTUALIZACIÓN", "MISE À JOUR", "AGGIORNAMENTO", "ATUALIZAÇÃO",
                        "UPDATE VERFÜGBAR", "アップデート");
    case CTR_UPDATE_DOWNLOADING:
        return CTR_TEXT("DOWNLOADING", "DESCARGANDO", "TÉLÉCHARGEMENT", "DOWNLOAD", "BAIXANDO", "DOWNLOAD",
                        "ダウンロード");
    case CTR_UPDATE_INSTALLING:
        return CTR_TEXT("INSTALLING", "INSTALANDO", "INSTALLATION", "INSTALLAZIONE", "INSTALANDO", "INSTALLATION",
                        "インストール");
    default:
        return CTR_TEXT("UPDATES", "ACTUALIZACIONES", "MISES À JOUR", "AGGIORNAMENTI", "ATUALIZAÇÕES", "UPDATES",
                        "アップデート");
    }
}

/* The window's text, in UTF-8, with the versions in it. */
static void UpdBody(char *out, size_t size)
{
    const char *f;

    switch (sUpd.state)
    {
    case CTR_UPDATE_CHECKING:
        snprintf(out, size, "%s",
                 CTR_TEXT("Looking for a new version...", "Buscando una versión nueva...",
                          "Recherche d'une nouvelle version...", "Ricerca di una nuova versione...",
                          "Procurando uma versão nova...", "Suche nach einer neuen Version...",
                          "あたらしい バージョンを さがしています..."));
        return;
    case CTR_UPDATE_OFFER:
        /* The game's font has no brackets. */
        f = CTR_TEXT("Version %s is out. You have %s. Download and install it? Installing it closes the game, "
                     "so save first.",
                     "Ya está la versión %s. Tienes la %s. ¿Descargarla e instalarla? Instalarla cierra el "
                     "juego, así que guarda antes.",
                     "La version %s est sortie. Vous avez la %s. La télécharger et l'installer ? L'installer "
                     "ferme le jeu, sauvegardez avant.",
                     "È uscita la versione %s. Hai la %s. Scaricarla e installarla? Installarla chiude il "
                     "gioco, quindi salva prima.",
                     "Saiu a versão %s. Você tem a %s. Baixar e instalar? Instalar fecha o jogo, então salve antes.",
                     "Version %s ist da. Du hast %s. Herunterladen und installieren? Das Installieren "
                     "schließt das Spiel, also vorher speichern.",
                     "バージョン %s が でました。 いまは %s です。 ダウンロードして インストールしますか? "
                     "インストールすると ゲームが とじます。 さきに レポートを かいてください。");
        snprintf(out, size, f, sUpd.version, sUpd.current);
        return;
    case CTR_UPDATE_LATEST:
        f = CTR_TEXT("You have the newest version, %s.", "Tienes la versión más nueva, la %s.",
                     "Vous avez la version la plus récente, la %s.", "Hai la versione più recente, la %s.",
                     "Você tem a versão mais nova, a %s.", "Du hast die neueste Version, %s.",
                     "さいしんの バージョン %s です。");
        snprintf(out, size, f, sUpd.current);
        return;
    case CTR_UPDATE_DOWNLOADING:
        f = CTR_TEXT("Version %s", "Versión %s", "Version %s", "Versione %s", "Versão %s", "Version %s",
                     "バージョン %s");
        snprintf(out, size, f, sUpd.version);
        return;
    case CTR_UPDATE_INSTALLING:
        snprintf(out, size, "%s",
                 CTR_TEXT("Confirm it in Android's window. The first time, Android asks you to let this app "
                          "install apps. Allow it, then come back.",
                          "Confírmala en la ventana de Android. La primera vez, Android te pide que dejes a esta "
                          "app instalar apps: permítelo y vuelve.",
                          "Confirmez dans la fenêtre d'Android. La première fois, Android demande d'autoriser "
                          "cette app à installer des apps : autorisez, puis revenez.",
                          "Confermala nella finestra di Android. La prima volta Android chiede di consentire a "
                          "questa app di installare app: consentilo e torna qui.",
                          "Confirme na janela do Android. Na primeira vez, o Android pede para deixar este app "
                          "instalar apps: permita e volte.",
                          "Bestätige es in Androids Fenster. Beim ersten Mal fragt Android, ob diese App Apps "
                          "installieren darf: erlaube es und komm zurück.",
                          "Android の がめんで かくにんしてください。"));
        return;
    }
    switch (sUpd.detail)
    {
    case CTR_UPDATE_FAIL_NETWORK:
        f = CTR_TEXT("GitHub could not be reached. Check the connection and try again.",
                     "No se pudo conectar con GitHub. Revisa la conexión y vuelve a probar.",
                     "Impossible de joindre GitHub. Vérifiez la connexion et réessayez.",
                     "Impossibile raggiungere GitHub. Controlla la connessione e riprova.",
                     "Não foi possível acessar o GitHub. Verifique a conexão e tente de novo.",
                     "GitHub ist nicht erreichbar. Prüfe die Verbindung und versuch es erneut.",
                     "GitHub に つながりません。");
        break;
    case CTR_UPDATE_FAIL_DOWNLOAD:
        f = CTR_TEXT("The download failed. Try again later.", "La descarga falló. Vuelve a probar más tarde.",
                     "Le téléchargement a échoué. Réessayez plus tard.", "Il download non è riuscito. Riprova più tardi.",
                     "O download falhou. Tente de novo mais tarde.",
                     "Der Download ist fehlgeschlagen. Versuch es später erneut.",
                     "ダウンロード できませんでした。");
        break;
    case CTR_UPDATE_FAIL_OTHER_APP:
        f = CTR_TEXT("That download is not an update of this app. Is this a development build?",
                     "Esa descarga no es una actualización de esta app. ¿Es una versión de desarrollo?",
                     "Ce téléchargement n'est pas une mise à jour de cette app. Est-ce une version de développement ?",
                     "Quel download non è un aggiornamento di questa app. È una versione di sviluppo?",
                     "Esse download não é uma atualização deste app. É uma versão de desenvolvimento?",
                     "Dieser Download ist kein Update dieser App. Ist das eine Entwicklerversion?",
                     "この アプリの アップデートでは ありません。");
        break;
    default:
        f = CTR_TEXT("The update was not installed.", "La actualización no se instaló.",
                     "La mise à jour n'a pas été installée.", "L'aggiornamento non è stato installato.",
                     "A atualização não foi instalada.", "Das Update wurde nicht installiert.",
                     "アップデートは インストール されませんでした。");
        break;
    }
    snprintf(out, size, "%s", f);
}

/* The window itself, on what is there. */
static void DrawUpdateBox(void)
{
    static u8 text[512];
    char body[400];
    int top = UPD_Y + 6 + UPD_TITLE_H + 6, bottom = UPD_BUTTON_Y - 4, room, lines, oy;
    const char *title = UpdTitle();

    Plate(UPD_X, UPD_Y, UPD_W, UPD_H, sCreamPlate, PLATE_STATE_NORMAL);
    oy = PlateEx(UPD_X + 6, UPD_Y + 6, UPD_W - 12, UPD_TITLE_H,
                 sUpd.state == CTR_UPDATE_FAILED ? sRedPlate : sUpd.state == CTR_UPDATE_OFFER ? sCardGreen : sSlate,
                 PLATE_STATE_NORMAL, 0, 30, 3, 0);
    TextIn(Ascii(title), UPD_X + 6, oy, UPD_W - 12, UPD_TITLE_H, FitFont(&sSmall, Ascii(title), UPD_W - 24), 'c',
           STYLE_WHITE, 6);

    UpdBody(body, sizeof(body));
    CtrLocale_ToGame(text, sizeof(text), body);
    if (sUpd.state == CTR_UPDATE_DOWNLOADING)
    {
        /* The version, the bar, and how far it is in MB. */
        int bx = UPD_X + 18, bw = UPD_W - 36, by = top + UPD_LINE_H + 12, fill = 0;
        char amount[48];

        TextIn(text, UPD_X + 6, top + 2, UPD_W - 12, UPD_LINE_H, &sSmall, 'c', STYLE_INK, 0);
        if (sUpd.total > 0)
        {
            int64_t done = sUpd.done < sUpd.total ? sUpd.done : sUpd.total;
            fill = (int)((bw - 4) * done / sUpd.total);
        }
        FillRgb(bx, by, bw, UPD_BAR_H, sPlateInk);
        FillRgb(bx + 2, by + 2, bw - 4, UPD_BAR_H - 4, sRule);
        if (fill > 0)
            FillRgb(bx + 2, by + 2, fill, UPD_BAR_H - 4, sEmerald);
        if (sUpd.total > 0)
            snprintf(amount, sizeof(amount), "%.1f / %.1f MB", sUpd.done / 1048576.0, sUpd.total / 1048576.0);
        else
            snprintf(amount, sizeof(amount), "%.1f MB", sUpd.done / 1048576.0);
        TextIn(Ascii(amount), UPD_X + 6, by + UPD_BAR_H + 6, UPD_W - 12, UPD_LINE_H, &sSmall, 'c', STYLE_INK, 0);
    }
    else
    {
        room = bottom - top;
        lines = TextLines(text, 0, 0, UPD_W - 24, UPD_LINE_H, room / UPD_LINE_H, &sSmall, STYLE_INK, FALSE);
        TextLines(text, UPD_X + 12, top + (room - lines * UPD_LINE_H) / 2, UPD_W - 24, UPD_LINE_H,
                  room / UPD_LINE_H, &sSmall, STYLE_INK, TRUE);
    }
    UpdButton(UPD_BUTTON_LEFT);
    if (UpdTwoButtons())
        UpdButton(UPD_BUTTON_RIGHT);
}

/* Into its own canvas: the bottom screen darkened, the window on it. */
static void DrawUpdate(void)
{
    u16 *dst = sDst;
    int ox = sOX, oy = sOY, cx0 = sClipX0, cy0 = sClipY0, cx1 = sClipX1, cy1 = sClipY1;

    for (int i = 0; i < W * H; ++i)
        sUpdCanvas[i] = (sCanvas[i] >> 1) & 0x7BEF;
    sDst = sUpdCanvas;
    sOX = sOY = 0;
    sClipX0 = sClipY0 = 0;
    sClipX1 = W;
    sClipY1 = H;
    DrawUpdateBox();
    sDst = dst;
    sOX = ox;
    sOY = oy;
    sClipX0 = cx0;
    sClipY0 = cy0;
    sClipX1 = cx1;
    sClipY1 = cy1;
}

static bool8 DrawUpdatePopup(const void *unused)
{
    int ox = sOX, oy = sOY;

    sOX = UPD_MARGIN - UPD_X;
    sOY = UPD_MARGIN - UPD_Y;
    DrawUpdateBox();
    sOX = ox;
    sOY = oy;
    return TRUE;
}

/* The single screen's: the window alone, over the darkened game. */
static void ShowUpdatePopup(bool8 fresh)
{
    static u32 pic[UPD_PIC_W * UPD_PIC_H];
    static CtrUpdateView drawn;
    static u8 drawnSel;

    fresh = fresh || drawnSel != sUpdSel || memcmp(&drawn, &sUpd, sizeof(drawn)) != 0;
    if (fresh)
    {
        drawn = sUpd;
        drawnSel = sUpdSel;
        OverlayPicture(DrawUpdatePopup, NULL, pic, UPD_PIC_W, UPD_PIC_H);
    }
    CtrVideo_Popup(pic, UPD_PIC_W, UPD_PIC_H, UPD_MARGIN, fresh);
}

static s8 UpdButtonAt(int tx, int ty)
{
    int x, w;

    if (ty < UPD_BUTTON_Y || ty >= UPD_BUTTON_Y + UPD_BUTTON_H + 2)
        return UPD_BUTTON_NONE;
    for (u8 b = 0; b < (UpdTwoButtons() ? 2 : 1); ++b)
    {
        UpdButtonRect(b, &x, &w);
        if (tx >= x && tx < x + w)
            return b;
    }
    return UPD_BUTTON_NONE;
}

static void UpdActivate(u8 which)
{
    PlaySE(SE_SELECT);
    CtrUpdate_Choose(sUpd.state == CTR_UPDATE_OFFER && which == UPD_BUTTON_LEFT ? CTR_UPDATE_CHOOSE_YES
                                                                               : CTR_UPDATE_CHOOSE_NO);
}

/* Each frame, before anything else reads the buttons and the touch: the
 * window's input and picture. TRUE while it is up (the screen's own taps and
 * buttons wait). */
static bool8 UpdateFrame(void)
{
    const CtrInput *in = CtrInput_Get();
    bool8 shown = CtrUpdate_Get(&sUpd), popup = CtrBottom_NewMenus();
    static bool8 wasPopup;
    bool8 fresh = !sUpdateShown || !wasPopup;

    if (!shown)
    {
        if (sUpdateShown)
        {
            /* Gone: the screen as it is, the closing press kept from the game. */
            AndroidVideo_BottomOverlay(NULL);
            CtrVideo_Popup(NULL, 0, 0, 0, FALSE);
            sUpdateShown = FALSE;
            sUpdPress = UPD_BUTTON_NONE;
            sSwallow = TRUE;
            sForceRedraw = TRUE;
        }
        sUpdLastState = CTR_UPDATE_NONE;
        return FALSE;
    }
    if (!sUpdateShown || sUpd.state != sUpdLastState)
    {
        /* A new window: an offer marks NO, the safe answer. */
        if (!sUpdateShown)
            sUpdAge = 0;
        sUpdSel = UpdTwoButtons() ? UPD_BUTTON_RIGHT : UPD_BUTTON_LEFT;
        sUpdPress = UPD_BUTTON_NONE;
        sUpdLastState = sUpd.state;
    }
    sUpdateShown = TRUE;
    if (sUpdAge < UPD_SETTLE)
        sUpdAge++;
    else if (popup)
    {
        sUpdPress = UPD_BUTTON_NONE;
        if ((in->down & (DPAD_LEFT | DPAD_RIGHT)) && UpdTwoButtons())
        {
            sUpdSel = !sUpdSel;
            PlaySE(SE_SELECT);
        }
        else if (in->down & A_BUTTON)
            UpdActivate(sUpdSel);
        else if (in->down & B_BUTTON)
            UpdActivate(UpdTwoButtons() ? UPD_BUTTON_RIGHT : UPD_BUTTON_LEFT);
    }
    else
    {
        if (in->touchActive)
        {
            sUpdTouchX = in->touchX;
            sUpdTouchY = in->touchY;
        }
        if (in->touchDown)
            sUpdPress = UpdButtonAt(in->touchX, in->touchY);
        else if (in->touchUp && sUpdPress != UPD_BUTTON_NONE)
        {
            s8 at = UpdButtonAt(sUpdTouchX, sUpdTouchY), was = sUpdPress;

            sUpdPress = UPD_BUTTON_NONE;
            if (at == was)
                UpdActivate((u8)was);
        }
        else if (in->touchActive && sUpdPress != UPD_BUTTON_NONE
                 && UpdButtonAt(in->touchX, in->touchY) != sUpdPress)
            sUpdPress = UPD_BUTTON_NONE;
        else if (!in->touchActive && (in->down & (DPAD_LEFT | DPAD_RIGHT)) && UpdTwoButtons())
        {
            sUpdSel = !sUpdSel;
            PlaySE(SE_SELECT);
        }
        else if (!in->touchActive && (in->down & A_BUTTON))
            UpdActivate(sUpdSel);
        else if (!in->touchActive && (in->down & B_BUTTON))
            UpdActivate(UpdTwoButtons() ? UPD_BUTTON_RIGHT : UPD_BUTTON_LEFT);
    }
    CtrUpdate_Get(&sUpd);
    if (sUpd.state == CTR_UPDATE_NONE)
        return TRUE;   /* closed by this press: gone next frame */
    wasPopup = popup;
    if (popup)
    {
        AndroidVideo_BottomOverlay(NULL);
        ShowUpdatePopup(fresh);
        return TRUE;
    }
    CtrVideo_Popup(NULL, 0, 0, 0, FALSE);
    DrawUpdate();
    AndroidVideo_BottomOverlay(sUpdCanvas);
    return TRUE;
}

#else

static bool8 UpdateFrame(void) { return FALSE; }

#endif
