/*
 * The decorations to put up, toss or trade for the single screen's menu
 * window (3ds_game_views.h). Included at the end of src/decoration.c (under
 * PLATFORM_3DS): it reads that file's own state. The list runs as always, on
 * the field, which the top screen holds meanwhile.
 */

bool8 CtrMenu_YesNoOpen(void);
const u8 *CtrMenu_Message(void);
const u16 *ObjectEventPaletteByTag(u16 paletteTag);

bool8 CtrDecor_IsOpen(void)
{
    return CtrUp_Is(&sCtrDecor, gMain.vblankCounter1) && gMain.callback2 == CB2_Overworld;
}

// The field's camera is the cursor's, putting a decoration down or away: it goes
// about the room while the player's object stands where it was, and the sprites
// at its middle are placed for the flat map (VoxelWorld_IsMapAvailable). The
// cursor waits with the dummy callback while a question is up; the player's
// own camera never has it.
bool8 CtrDecor_CursorOnMap(void)
{
    const struct Sprite *camera = &gSprites[gFieldCamera.spriteId];

    return gFieldCamera.spriteId != 0 && gFieldCamera.spriteId < MAX_SPRITES && camera->inUse
        && (camera->callback == InitializePuttingAwayCursorSprite || camera->callback == InitializePuttingAwayCursorSprite2
         || camera->callback == InitializeCameraSprite1 || camera->callback == SpriteCallbackDummy);
}

// Its picture, as AddDecorationIconObject finds it, without a sprite: the
// icon, the metatiles of the base, or the doll as it stands on the field.
static void CtrDecor_ViewPic(struct CtrWindowListView *view, u8 decor)
{
    static struct {
        bool8 valid;
        u8 decor, w, h;
        u16 ALIGNED(4) pal[16];
        u8 ALIGNED(4) pic[sizeof(view->pic)];
    } shown;

    if (!shown.valid || shown.decor != decor)
    {
        const struct Decoration *decoration = &gDecorations[decor];

        memset(&shown, 0, sizeof(shown));
        shown.valid = TRUE;
        shown.decor = decor;
        if (gDecorIconTable[decor][0] != NULL)
        {
            LZDecompressWram(gDecorIconTable[decor][0], shown.pic);
            LZDecompressWram(gDecorIconTable[decor][1], shown.pal);
            shown.w = shown.h = 3;
        }
        else if (decoration->permission == DECORPERM_SPRITE)
        {
            const struct ObjectEventGraphicsInfo *info = GetObjectEventGraphicsInfo(decoration->tiles[0]);
            const u16 *pal = ObjectEventPaletteByTag(info->paletteTag);
            u32 size = info->width * info->height / 2;

            if (pal != NULL && size <= sizeof(shown.pic))
            {
                memcpy(shown.pic, Port_ResolveAssetPointer(info->images[0].data), size);
                memcpy(shown.pal, Port_ResolveAssetPointer(pal), sizeof(shown.pal));
                shown.w = info->width / 8;
                shown.h = info->height / 8;
            }
        }
        else
        {
            static struct PlaceDecorationGraphicsDataBuffer data;
            u32 size = sDecorShapeSizes[decoration->shape] * TILE_SIZE_4BPP;

            ClearPlaceDecorationGraphicsDataBuffer(&data);
            data.decoration = decoration;
            SetDecorSelectionMetatiles(&data);
            SetDecorSelectionBoxTiles(&data);
            CopyPalette(data.palette, SECRET_BASE_METATILES[(decoration->tiles[0] * NUM_TILES_PER_METATILE) + 7] >> 12);
            if (size <= sizeof(shown.pic))
            {
                memcpy(shown.pic, data.image, size);
                memcpy(shown.pal, data.palette, sizeof(shown.pal));
                shown.w = decoration->shape == DECORSHAPE_2x1 ? 4 : 2;
                shown.h = decoration->shape == DECORSHAPE_1x2 ? 4 : 2;
            }
        }
    }
    view->picW = shown.w;
    view->picH = shown.h;
    memcpy(view->picPal, shown.pal, sizeof(view->picPal));
    memcpy(view->pic, shown.pic, sizeof(view->pic));
}

bool8 CtrDecor_GetView(struct CtrWindowListView *view)
{
    TaskFunc func = gTasks[sCtrDecorTask].func;
    u8 i;

    memset(view, 0, sizeof(*view));
    if (!CtrDecor_IsOpen() || gCurDecorationItems == NULL)
        return FALSE;
    CopyDecorationCategoryName(view->title, sCurDecorationCategory);
    CtrWindowList_Rows(view, sDecorationsScrollOffset, sDecorationsCursorPos, sNumOwnedDecorationsInCurCategory + 1);
    for (i = 0; i < CTR_WL_ROWS; i++)
        view->values[i][0] = EOS;
    for (i = 0; i < view->numRows; i++)
    {
        u16 at = view->scroll + i;

        if (at >= sNumOwnedDecorationsInCurCategory)
        {
            CtrView_CopyText(view->names[i], gText_Cancel, sizeof(view->names[i]));
            continue;
        }
        CtrView_CopyText(view->names[i], gDecorations[gCurDecorationItems[at]].name, sizeof(view->names[i]));
        view->marks[i] = IsDecorationIndexInSecretBase(at + 1) ? CTR_WL_MARK_BASE
                       : IsDecorationIndexInPlayersRoom(at + 1) ? CTR_WL_MARK_ROOM : 0;
    }
    // One just tossed leaves the cursor past the list until it is drawn again.
    if (view->cursor >= view->numRows)
        view->cursor = view->numRows - 1;
    if (view->at >= 0)
        CtrDecor_ViewPic(view, gCurDecorationItems[view->at]);
    if (CtrMenu_YesNoOpen())
    {
        view->state = CTR_WL_YESNO;
        CtrView_CopyText(view->text, CtrMenu_Message(), sizeof(view->text));
    }
    else if (func == HandleDecorationItemsMenuInput || func == ShowDecorationItemsWindow || func == Task_ShowDecorationItemsWindow
          || func == Task_InitDecorationItemsWindow)
    {
        view->state = func == HandleDecorationItemsMenuInput ? CTR_WL_LIST : CTR_WL_BUSY;
        CtrView_CopyText(view->text, view->at >= 0 ? gDecorations[gCurDecorationItems[view->at]].description : gText_GoBackPrevMenu,
                         sizeof(view->text));
    }
    else
    {
        view->state = CTR_WL_MESSAGE;
        view->waiting = func == ReturnToDecorationItemsAfterInvalidSelection;
        CtrView_CopyText(view->text, CtrMenu_Message(), sizeof(view->text));
    }
    return TRUE;
}
