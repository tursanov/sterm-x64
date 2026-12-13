#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <unistd.h>
#include <sys/param.h>
#include <ctype.h>

#include "sysdefs.h"
#include "kbd.h"
#include "gui/gdi.h"
#include "gui/dialog.h"
#include "gui/cart.h"
#include "gui/forms.h"
#include "gui/fa.h"

#include "pos/pos.h"
#include "pos/command.h"

#include "kkt/kkt.h"

#include "kkt/fd/fd.h"
#include "kkt/fd/tlv.h"
#include "kkt/fdo.h"
#include "termlog.h"

/* Скроллбар справа от области корзины */
#define CART_SCROLLBAR_WIDTH       4    /* толщина ползунка/трека */
#define CART_SCROLLBAR_MARGIN      0     /* отступ от краёв трека */
#define CART_SCROLLBAR_MIN_THUMB   20    /* минимальная высота ползунка */
#define CART_SCROLLBAR_TOP_PAD     5   /* отступ сверху от вьюпорта до трека */
#define CART_SCROLLBAR_BOTTOM_PAD  5   /* отступ снизу от трека до края */

#define CART_SCROLL_BOTTOM_GAP 0
#define CART_SCROLL_TOP_GAP 0

int cart_start_y = 0;

bool is_admin_mode() {
	return (kt != key_reg);
}

/*
 * Состояние активного снимка current_cheque:
 *   NONE    нет снимка (или он только что откатан / ещё не проверялся);
 *   MATCH   чек есть в ФН и совпадает со снимком: нужно просто напечатать
 *            последний документ;
 *   ERROR   чек с ошибкой: только через "Чек с ошибкой формирования"
 *            под администратором.
 *
 * Устанавливается в check_last_cheque(); используется в ui_cart_redraw_all()
 * (баннер) и process_print_docs() (сообщение при нажатии "Печать").
 */
enum {
    CURRENT_CHEQUE_NONE  = 0,
    CURRENT_CHEQUE_MATCH = 1,
    CURRENT_CHEQUE_ERROR = 2,
};
static int current_cheque_state = CURRENT_CHEQUE_NONE;

static bool cart_toggle_document(ui_subcart_t *sc, ui_doc_t *doc, bool ctrl);
static void ui_cart_process_delete(void);
static void ui_cart_move_subcart(bool up);
static bool cart_has_docs_pending_printing(void);   /* NEW */
int check_last_cheque(void);

extern void after_silent_create_doc(uint8_t doc_type, uint32_t doc_no, uint32_t doc_sign);


static void update_cheque(void *arg __attribute__((unused))) {
	kbd_flush_queue();
	//cheque_draw();
}


static size_t get_phone(char *src, char *dst) {
	if (src == NULL)
		return 0;
	char ch = *src;
	size_t len = 0;
	if (ch == '8') {
		*dst++ = '+';
		*dst++ = '7';
		len += 2;
		src++;
	} else if (isdigit(ch)) {
		*dst++ = '+';
		len++;
	}

	while (*src) {
		*dst++ = *src++;
		len++;
	}
	*dst = 0;

	return len;
}




GCPtr cart_screen = NULL;
FontPtr cart_fnt = NULL;
FontPtr cart_sfnt = NULL;
ui_cart_t *ui_cart = NULL;
ui_subcart_t *ui_sel_subcart = NULL;
int ui_sel_subcart_index = -1;
int cart_scroll_y = 0;

void process_docs();
bool print_cheque(SubCart *sc, list_t *klist);
void ui_select_next_subcart();
void ui_select_prev_subcart();
void get_doc_selection(list_t* sel);
void ui_cart_select_documents();


void ui_cart_create()
{
    cart_scroll_y = 0;
    cart_start_y = pos_incomplete_op ? 35 : 0;
    
	pos_incomplete_op = pos_check_last_operation();
	
	printf("ui_cart_create: pos_incomplete_op: %d\n", pos_incomplete_op);

	if (ui_cart != NULL)
	{
		ui_cart_destroy();
	}
	
    int r = check_last_cheque();
    if (r == 1 || r == 2
        || (r != 0 && current_cheque_active())) {
        cart_build();
    }
    
    printf("check_last_cheque: %d\n", r);

	ui_cart = __new(ui_cart_t);
	ui_cart->subcarts = __calloc(MAX_SUB_CART, ui_subcart_t);
	ui_sel_subcart = NULL;
	ui_sel_subcart_index = -1;

    bool first = true;
	for (int i = 0; i < cart.ordered_count; i++)
	{
		SubCart *val = cart.ordered[i];
		if (val->documents.count > 0)
		{
		    int n = ui_cart->subcart_count;
			ui_subcart_t *sc = &ui_cart->subcarts[n];
			
			if (first)
			{
			    ui_sel_subcart = sc;
			    ui_sel_subcart_index = n;
			}
			
			ui_subcart_init(sc, val, first);
			
			first = false;
			
			ui_cart->subcart_count++;
		}
	}
	
	ui_cart_select_documents();
}

void ui_cart_select_documents()
{
	LIST_INIT(sel, NULL);
	get_doc_selection(&sel);
	
	printf("sel.count = %lu, sel.head: %p\n", sel.count, sel.head);

    for (int i = 0; i < ui_cart->subcart_count; i++)
    {
		ui_subcart_t *sc = &ui_cart->subcarts[i];
		
		for (int j = 0; j < sc->doc_count; j++)
		{
            ui_doc_t *d = &sc->docs[j];
            
            for (list_item_t *li = sel.head; li != NULL; li = li->next)
            {
                D *x = LIST_ITEM(li, D);
                
                //printf("x = %p, d->val = %p\n", x, d->val);
                
                if (d->val == x)
                {
                    d->selected = true;
                }
            }
        }
    }
    
    list_clear(&sel);
}

void ui_cart_destroy()
{
    if (!ui_cart)
    {
        return;
    }

	for (int i = 0; i < ui_cart->subcart_count; i++)
	{
		ui_subcart_free(&ui_cart->subcarts[i]);
	}

	free(ui_cart->subcarts);
	free(ui_cart);
	ui_cart = NULL;
}

void ui_cart_calc_bounds()
{
    if (!ui_cart)
    {
        return;
    }
    
	for (int i = 0; i < ui_cart->subcart_count; i++)
	{
		ui_subcart_t *sc = &ui_cart->subcarts[i];
		ui_subcart_calc_bounds(sc);
	}
}

/*
 * Общая высота всех подкорзин (без верхнего и нижнего паддинга).
 */
static int cart_content_total_height(void)
{
	int total = 0;
	int n = ui_cart->subcart_count;
	for (int i = 0; i < n; i++)
		total += ui_cart->subcarts[i].height;
	if (n > 1)
		total += (n - 1) * CART_YGAP;
	return total;
}

/*
 * Абсолютная Y-координата верхней границы подкорзины (без учёта скролла).
 */
static int ui_subcart_get_abs_y(ui_subcart_t *sc)
{
	int y = CART_YGAP + cart_start_y;
	for (int i = 0; i < ui_cart->subcart_count; i++) {
		ui_subcart_t *_sc = &ui_cart->subcarts[i];
		if (_sc == sc)
			return y;
		y += _sc->height + CART_YGAP;
	}
	return 0;
}

/*
 * Абсолютная Y-координата панели кнопок (ACTION / DELETE) подкорзины.
 * Соответствует y, с которого ui_subcart_draw начинает рисовать кнопки:
 *   заголовок подкорзины + заголовок таблицы + все документы.
 */
static int ui_subcart_get_buttons_abs_y(ui_subcart_t *sc)
{
    int y = ui_subcart_get_abs_y(sc);
    y += CART_YGAP * 4 + cart_fnt->max_height * 2;
    for (int i = 0; i < sc->doc_count; i++)
        y += sc->docs[i].height + CART_YGAP_DOC;
    return y;
}

static int ui_subcart_get_selected_abs_y(ui_subcart_t *sc)
{
    /* Если выделена кнопка (Tab переключил на ACTION / DELETE),
     * цель ? кнопка, а не документ. */
    if (sc_action_selected(sc) || sc_delete_selected(sc))
        return ui_subcart_get_buttons_abs_y(sc);

    int y = ui_subcart_get_abs_y(sc);
    y += CART_YGAP * 4 + cart_fnt->max_height * 2;
    if (sc->tab_selected_doc >= 0) {
        for (int i = 0; i < sc->tab_selected_doc; i++)
            y += sc->docs[i].height + CART_YGAP_DOC;
    }
    return y;
}

static int ui_subcart_get_selected_height(ui_subcart_t *sc)
{
    if (sc_action_selected(sc) || sc_delete_selected(sc))
        return CART_BUTTON_HEIGHT;
    if (sc->tab_selected_doc >= 0)
        return sc->docs[sc->tab_selected_doc].height;
    return CART_BUTTON_HEIGHT;
}

/*
 * Рисует вертикальный скроллбар справа от области корзины.
 *
 * Трек занимает всю высоту экрана минус отступы CART_SCROLLBAR_TOP_PAD
 * (сверху, от y=0) и CART_SCROLLBAR_BOTTOM_PAD (снизу, от y=DISCY).
 * Внутри трека ? маленький CART_SCROLLBAR_MARGIN между треком и ползунком.
 *
 * Высота и позиция ползунка рассчитываются от реального диапазона прокрутки
 * (viewport), а не от высоты трека ? иначе при наличии баннера незавершённой
 * операции ползунок двигался бы непропорционально фактическому скроллу.
 *
 * Если содержимое полностью влезает в вьюпорт ? скроллбар не рисуется.
 */
static void ui_cart_draw_scrollbar(void)
{
    if (ui_cart == NULL || ui_cart->subcart_count == 0)
        return;

    /* Трек ? по краям экрана, независимо от cart_start_y. */
    int track_top    = CART_SCROLLBAR_TOP_PAD;
    int track_bottom = DISCY - CART_SCROLLBAR_BOTTOM_PAD;
    int track_h      = track_bottom - track_top;

    if (track_h <= 2 * CART_SCROLLBAR_MARGIN)
        return;

    /* Реальная видимая область контента (учитывает баннер). */
    int viewport_h = DISCY - cart_start_y;
    if (viewport_h <= 0)
        return;

    int content_h = cart_content_total_height()
                  + CART_YGAP + CART_SCROLL_BOTTOM_GAP;
    if (content_h <= viewport_h)
        return;                                 /* всё видно ? скроллбар не нужен */

    int max_scroll = content_h - viewport_h;
    if (max_scroll <= 0)
        return;

    int bar_x = DISCX - CART_SCROLLBAR_WIDTH - CART_SCROLLBAR_MARGIN;
    int bar_w = CART_SCROLLBAR_WIDTH;

    /* --- Трек (светлая полоса) --- */
    fill_rect(cart_screen,
              bar_x,
              track_top + CART_SCROLLBAR_MARGIN,
              bar_w,
              track_h - CART_SCROLLBAR_MARGIN * 2,
              0,
              clSilver, clSilver);

    /* --- Ползунок --- */
    /* Пропорционален доле видимой части от всего контента.
     * Рассчитывается от track_h (визуальная длина трека),
     * а не от viewport_h ? иначе ползунок ?прилипнет? к одному краю. */
    int thumb_h = (int)((int64_t)track_h * viewport_h / content_h);
    if (thumb_h < CART_SCROLLBAR_MIN_THUMB)
        thumb_h = CART_SCROLLBAR_MIN_THUMB;
    int max_thumb_h = track_h - CART_SCROLLBAR_MARGIN * 2;
    if (thumb_h > max_thumb_h)
        thumb_h = max_thumb_h;

    if (cart_scroll_y < 0)
        cart_scroll_y = 0;
    if (cart_scroll_y > max_scroll)
        cart_scroll_y = max_scroll;

    int free_space = track_h - CART_SCROLLBAR_MARGIN * 2 - thumb_h;
    int thumb_y = track_top + CART_SCROLLBAR_MARGIN
                + (int)((int64_t)cart_scroll_y * free_space / max_scroll);

    fill_rect(cart_screen,
              bar_x,
              thumb_y,
              bar_w,
              thumb_h,
              1,
              RGB(0, 128, 0),
              RGB(0, 200, 0));
}

/*
 * Подогнать cart_scroll_y так, чтобы выбранный элемент был полностью виден.
 *
 * Логика:
 *   - если элемент выше вьюпорта ? показываем его верх;
 *   - если элемент ушёл выше вьюпорта ? сдвигаем содержимое вниз (уменьшаем скролл);
 *   - если элемент ушёл ниже вьюпорта ? сдвигаем содержимое вверх так,
 *     чтобы нижняя граница элемента совпала с нижней границей вьюпорта.
 */
static void ui_cart_ensure_visible(void)
{
    if (ui_sel_subcart == NULL)
        return;

    ui_subcart_t *sc = ui_sel_subcart;
    int viewport_top = cart_start_y;
    int viewport_h = DISCY - cart_start_y;
    if (viewport_h <= 0)
        return;

    /*
     * Случай ?выбрана кнопка? (Tab перевёл фокус на ACTION или DELETE).
     * Прокручиваем так, чтобы нижняя граница подкорзины (панель кнопок +
     * её нижний бордер + CART_YGAP*3 отступ) была видна внизу вьюпорта
     * с зазором CART_SCROLL_BOTTOM_GAP.
     *
     * При этом игнорируем положение выделенного документа: пользователь
     * явно переключил фокус на кнопки и хочет их видеть.
     */
    if (sc_action_selected(sc) || sc_delete_selected(sc)) {
        int subcart_bottom =
            ui_subcart_get_abs_y(sc) + sc->height;
        int bottom_scroll =
            subcart_bottom
            - (viewport_top + viewport_h - CART_SCROLL_BOTTOM_GAP);
        if (bottom_scroll < 0)
            bottom_scroll = 0;
        cart_scroll_y = bottom_scroll;
    } else {
        /* Случай ?выбран документ?. */
        int abs_y = ui_subcart_get_selected_abs_y(sc);
        int h_sel = ui_subcart_get_selected_height(sc);

        if (h_sel > viewport_h) {
            cart_scroll_y = abs_y - viewport_top;
        } else {
            int drawn_y = abs_y - cart_scroll_y;
            if (drawn_y < viewport_top) {
                cart_scroll_y = abs_y - viewport_top;
            } else if (drawn_y + h_sel
                    > viewport_top + viewport_h - CART_SCROLL_BOTTOM_GAP) {
                cart_scroll_y = abs_y + h_sel
                              - (viewport_top + viewport_h
                                 - CART_SCROLL_BOTTOM_GAP);
            }
        }

        /* Последний документ ? заодно подтягиваем панель кнопок. */
        if (sc->tab_selected_doc == (int)sc->doc_count - 1) {
            int btn_bottom =
                ui_subcart_get_buttons_abs_y(sc) + CART_BUTTON_HEIGHT;
            int needed = btn_bottom
                       - (viewport_top + viewport_h - CART_SCROLL_BOTTOM_GAP);
            if (cart_scroll_y < needed)
                cart_scroll_y = needed;
        }

        /* Первый документ ? верхняя граница подкорзины в кадре.
         * Только в этом режиме (флаг NONE), чтобы не перебивать
         * прокрутку до кнопок при Tab. */
        if (sc->tab_selected_doc == 0) {
            int subcart_top_scroll =
                ui_subcart_get_abs_y(sc) - viewport_top - CART_SCROLL_TOP_GAP;
            if (subcart_top_scroll < 0)
                subcart_top_scroll = 0;
            if (cart_scroll_y > subcart_top_scroll)
                cart_scroll_y = subcart_top_scroll;
        }
    }

    if (cart_scroll_y < 0)
        cart_scroll_y = 0;

    int max_scroll = cart_content_total_height()
                   + CART_YGAP + CART_SCROLL_BOTTOM_GAP - viewport_h;
    if (max_scroll < 0)
        max_scroll = 0;
    if (cart_scroll_y > max_scroll)
        cart_scroll_y = max_scroll;
}
/*
 * Прокрутить так, чтобы верхняя граница подкорзины оказалась
 * у верхнего края вьюпорта (с небольшим отступом).
 * Используется при переключении между подкорзинами (PgUp/PgDn).
 *
 * При короткой подкорзине (влезает в экран) это естественно ставит
 * кнопки её нижнего ряда близко к нижнему краю видимой области.
 * При длинной подкорзине ? показывает её сверху (документы видны),
 * кнопки окажутся ниже вьюпорта; до них можно добраться Tab'ом
 * (там сработает ui_cart_ensure_visible).
 */
static void ui_cart_scroll_to_subcart_top(ui_subcart_t *sc)
{
    if (sc == NULL)
        return;

    int viewport_top = cart_start_y;
    int viewport_h = DISCY - cart_start_y;
    if (viewport_h <= 0)
        return;

    int subcart_abs_y = ui_subcart_get_abs_y(sc);
    cart_scroll_y = subcart_abs_y - viewport_top - CART_SCROLL_TOP_GAP;

    if (cart_scroll_y < 0)
        cart_scroll_y = 0;

    int max_scroll = cart_content_total_height()
                   + CART_YGAP
                   + CART_SCROLL_BOTTOM_GAP
                   - viewport_h;
    if (max_scroll < 0)
        max_scroll = 0;
    if (cart_scroll_y > max_scroll)
        cart_scroll_y = max_scroll;
}

void ui_cart_redraw_all()
{
	ClearGC(cart_screen, clSilver);

	ui_cart_calc_bounds();
	
	
    bool has_active_cheque = current_cheque_active();
    bool print_last_only = has_active_cheque
        && current_cheque_state == CURRENT_CHEQUE_MATCH;

    if (pos_incomplete_op || has_active_cheque) {
        cart_start_y = 35;
    } else {
        cart_start_y = 0;
    }

	/*
	 * Рисуем подкорзины с учётом скролла.
	 * Подкорзины, полностью ушедшие над вьюпортом, не рисуем ?
	 * они всё равно будут затёрты серебром ниже.
	 * Как только y вышел за нижнюю границу панели ? обрываем цикл.
	 */
	int y = CART_YGAP + cart_start_y - cart_scroll_y;
	for (int i = 0; i < ui_cart->subcart_count; i++) {
		ui_subcart_t *sc = &ui_cart->subcarts[i];

		if (y >= DISCY)
			break;

		if (y + sc->height > cart_start_y)
			ui_subcart_draw(sc, y);

		y += sc->height + CART_YGAP;
	}

	/*
	 * Затираем всё, что оказалось выше вьюпорта (включая область,
	 * где потом будет нарисован баннер незавершённой операции).
	 * Это нужно, потому что GDI не умеет клиппинг, а контент,
	 * сдвинутый скроллом вверх, может заехать на баннер.
	 */
	if (cart_start_y > 0) {
		fill_rect(cart_screen, 0, 0, DISCX, cart_start_y,
		          0, clSilver, clSilver);
	}
	
	ui_cart_draw_scrollbar();

    if (pos_incomplete_op || has_active_cheque) {
        const char *text;
        if (has_active_cheque && print_last_only) {
            /* Короткий вариант  чтобы влезло в одну строку баннера.
             * Полный текст выдаётся в message_box при нажатии "Печать". */
            text = "ВНИМАНИЕ! Чек не отпечатан. "
                   "Отпeчатайте в Печать последнего сформированного документа";
        } else if (has_active_cheque) {
            text = "ВНИМАНИЕ! Есть чек с ошибкой формирования  "
                   "обработайте его в меню \"Чек с ошибкой формирования\"";
        } else {
            text = "ВНИМАНИЕ! Имеется незавершенная операция в ИПТ";
        }

        int bx = CART_XGAP * 3;
        int by = CART_YGAP;
        int bw = DISCX - CART_XGAP * 6;
        int bh = CART_BUTTON_HEIGHT;

        fill_rect(cart_screen, bx, by, bw, bh,
                  2, RGB(200, 100, 100), RGB(200, 150, 150));

        int tw = GetTextWidth(cart_screen, text);
        bx += (bw - tw) / 2;
        by += (bh - GetTextHeight(cart_screen)) / 2;
        SetTextColor(cart_screen, RGB(100, 50, 50));
        TextOut(cart_screen, bx, by, text);
    }
    
	if (ui_cart->subcart_count == 0) {
		draw_button(cart_screen,
		    CART_XGAP * 3, CART_YGAP + cart_start_y,
		    DISCX - CART_XGAP * 6, CART_BUTTON_HEIGHT,
		    "Нет документов для обработки",
		    true);
	}
}
void ui_cart_draw(GCPtr s, FontPtr f, FontPtr sf)
{
	cart_screen = s;
	cart_fnt = f;
	cart_sfnt = sf;
	
	SetFont(cart_screen, cart_fnt);

	ui_cart_redraw_all();
}

int ui_cart_get_y(ui_subcart_t *sc)
{
	int y = CART_YGAP + cart_start_y;
	for (int i = 0; i < ui_cart->subcart_count; i++)
	{
		ui_subcart_t *_sc = &ui_cart->subcarts[i];
		
		if (_sc == sc)
		{
    		printf("ui_cart_get_y: i: %d, y: %d\n", i, y);
		    return y;
		}
		
		y += _sc->height + CART_YGAP;
   		printf("ui_cart_get_y: sc->height: %d\n", _sc->height);
	}
	
	return 0;
}

static void ui_cart_tab_select_next(void)
{
    ui_subcart_t *sc = ui_sel_subcart;
    if (sc == NULL)
        return;

    bool action_en = sc_action_enabled(sc);
    bool delete_en = sc_delete_enabled(sc);

    if (sc_action_selected(sc)) {
        /* ACTION -> DELETE, если активна */
        if (delete_en) {
            sc->tab_selected_flags = CART_TAB_SELECTED_DELETE;
        } else if (sc->tab_selected_doc >= 0) {
            /* иначе возвращаемся на ранее выбранный документ */
            sc->tab_selected_flags = CART_TAB_SELECTED_NONE;
        }
        /* если DELETE неактивна и документа нет ? остаёмся на ACTION */
    }
    else if (sc_delete_selected(sc)) {
        /* DELETE -> документ (тот, что был) */
        if (sc->tab_selected_doc >= 0) {
            sc->tab_selected_flags = CART_TAB_SELECTED_NONE;
        } else if (action_en) {
            /* если документа не было (теоретически) ? на ACTION */
            sc->tab_selected_flags = CART_TAB_SELECTED_ACTION;
        }
    }
    else if (sc->tab_selected_doc >= 0) {
        /* документ -> ACTION (или DELETE, если ACTION неактивна) */
        if (action_en) {
            sc->tab_selected_flags = CART_TAB_SELECTED_ACTION;
        } else if (delete_en) {
            sc->tab_selected_flags = CART_TAB_SELECTED_DELETE;
        }
        /* если обе неактивны ? остаёмся на документе */
    }

    ui_cart_ensure_visible();
    ui_cart_redraw_all();
}

static void ui_cart_tab_select_prev(void)
{
    ui_subcart_t *sc = ui_sel_subcart;
    if (sc == NULL)
        return;

    bool action_en = sc_action_enabled(sc);
    bool delete_en = sc_delete_enabled(sc);

    if (sc_action_selected(sc)) {
        /* ACTION -> документ */
        if (sc->tab_selected_doc >= 0) {
            sc->tab_selected_flags = CART_TAB_SELECTED_NONE;
        }
    }
    else if (sc_delete_selected(sc)) {
        /* DELETE -> ACTION, иначе -> документ */
        if (action_en) {
            sc->tab_selected_flags = CART_TAB_SELECTED_ACTION;
        } else if (sc->tab_selected_doc >= 0) {
            sc->tab_selected_flags = CART_TAB_SELECTED_NONE;
        }
    }
    else if (sc->tab_selected_doc >= 0) {
        /* документ -> DELETE, иначе -> ACTION */
        if (delete_en) {
            sc->tab_selected_flags = CART_TAB_SELECTED_DELETE;
        } else if (action_en) {
            sc->tab_selected_flags = CART_TAB_SELECTED_ACTION;
        }
    }

    ui_cart_ensure_visible();
    ui_cart_redraw_all();
}

static void ui_cart_doc_select_next(void)
{
    ui_subcart_t *sc = ui_sel_subcart;
    if (sc == NULL || sc->doc_count == 0)
        return;

    sc->tab_selected_flags = CART_TAB_SELECTED_NONE;
    if (sc->tab_selected_doc < 0)
        sc->tab_selected_doc = 0;
    else if (sc->tab_selected_doc < (int)sc->doc_count - 1)
        sc->tab_selected_doc++;

    ui_cart_ensure_visible();
    ui_cart_redraw_all();
}

static void ui_cart_doc_select_prev(void)
{
    ui_subcart_t *sc = ui_sel_subcart;
    if (sc == NULL || sc->doc_count == 0)
        return;

    sc->tab_selected_flags = CART_TAB_SELECTED_NONE;
    if (sc->tab_selected_doc < 0)
        sc->tab_selected_doc = 0;
    else if (sc->tab_selected_doc > 0)
        sc->tab_selected_doc--;

    ui_cart_ensure_visible();
    ui_cart_redraw_all();
}

void ui_select_next_subcart()
{
    if (ui_cart->subcart_count == 0)
        return;

    if (ui_sel_subcart_index >= (int)ui_cart->subcart_count - 1)
        return;

    /* Сброс выделения в текущей (уходящей) подкорзине */
    if (ui_sel_subcart != NULL) {
        ui_sel_subcart->tab_selected_doc = -1;
        ui_sel_subcart->tab_selected_flags = CART_TAB_SELECTED_NONE;
    }

    ui_sel_subcart_index += 1;
    ui_sel_subcart = &ui_cart->subcarts[ui_sel_subcart_index];

    /* Курсор ? на первый документ новой подкорзины */
    ui_sel_subcart->tab_selected_flags = CART_TAB_SELECTED_NONE;
    ui_sel_subcart->tab_selected_doc = 0;

    ui_cart_scroll_to_subcart_top(ui_sel_subcart);
    ui_cart_redraw_all();
}

void ui_select_prev_subcart()
{
    if (ui_cart->subcart_count == 0)
        return;

    if (ui_sel_subcart_index <= 0)
        return;

    /* Сброс выделения в текущей (уходящей) подкорзине */
    if (ui_sel_subcart != NULL) {
        ui_sel_subcart->tab_selected_doc = -1;
        ui_sel_subcart->tab_selected_flags = CART_TAB_SELECTED_NONE;
    }

    ui_sel_subcart_index -= 1;
    ui_sel_subcart = &ui_cart->subcarts[ui_sel_subcart_index];

    /* Курсор ? на первый документ новой подкорзины */
    ui_sel_subcart->tab_selected_flags = CART_TAB_SELECTED_NONE;
    ui_sel_subcart->tab_selected_doc = 0;

    ui_cart_scroll_to_subcart_top(ui_sel_subcart);
    ui_cart_redraw_all();
}

/*
 * Перемещение выделенной подкорзины вверх/вниз в пользовательском порядке.
 *
 *   up = true  -> поменять местами с предыдущей подкорзиной
 *   up = false -> поменять местами со следующей
 *
 * Если перемещение невозможно (первая/последняя), ничего не делает.
 *
 * Меняет порядок в двух местах:
 *   - ui_cart->subcarts[] ? то, что видит оператор;
 *   - cart.ordered[]      ? ?истина? для последующих ui_cart_create().
 *
 * ВАЖНО: полная перестройка cart_build() (после удаления/проведения
 * документов) сбрасывает порядок к дефолтному из cart_order(). Если нужно
 * сохранять порядок между сессиями ? нужен отдельный persistent-механизм
 * (см. комментарий в конце функции).
 */
static void ui_cart_move_subcart(bool up)
{
    if (ui_cart == NULL || ui_sel_subcart == NULL)
        return;
    if (ui_cart->subcart_count < 2)
        return;
        
    /*
     * Пока в корзине есть документы, ожидающие печати (bank_state ==
     * SUCCESS) или идёт формирование чека  менять порядок подкорзин
     * нельзя: сначала нужно напечатать предназначенные для печати
     * документы, чтобы оператор не перепутал их с новым порядком.
     */
    if (cart_has_docs_pending_printing())
        return;        

    int src = ui_sel_subcart_index;
    int dst = up ? src - 1 : src + 1;
    if (dst < 0 || dst >= (int)ui_cart->subcart_count)
        return;

    /* Swap UI-элементов (полное копирование структуры:
     * указатель на docs, val, состояние выделения и т.д.) */
    ui_subcart_t tmp = ui_cart->subcarts[src];
    ui_cart->subcarts[src] = ui_cart->subcarts[dst];
    ui_cart->subcarts[dst] = tmp;

    /* Swap в cart.ordered[] ? только если массивы синхронны по длине.
     * В норме: cart.ordered включает только непустые подкорзины,
     * и ui_cart->subcarts строится ровно из них же. */
    if ((int)cart.ordered_count == (int)ui_cart->subcart_count
        && dst < (int)cart.ordered_count) {
        SubCart *tmp_o = cart.ordered[src];
        cart.ordered[src] = cart.ordered[dst];
        cart.ordered[dst] = tmp_o;
    }

    /* Наша подкорзина теперь по индексу dst. Указатель ui_sel_subcart
     * до этого указывал на &ui_cart->subcarts[src] ? тот же адрес,
     * но содержимое там теперь другое. Перенаправляем. */
    ui_sel_subcart_index = dst;
    ui_sel_subcart = &ui_cart->subcarts[dst];

    /* Скроллим к верху подкорзины на новом месте. */
    ui_cart_scroll_to_subcart_top(ui_sel_subcart);
    ui_cart_redraw_all();
}

void ui_cart_process_enter()
{
    ui_subcart_t *sc = ui_sel_subcart;
    if (sc == NULL)
    {
        return;
    }

    printf("ui_cart_process_enter start\n");

    /*
     * Порядок важен: если фокус на кнопке, приоритет у кнопки.
     * tab_selected_doc при этом может быть >= 0 ? это ?документ,
     * к которому вернёмся при повторном Tab?, а не цель Enter.
     */
    if (sc_action_selected(sc))
    {
        process_docs();
    }
    else if (sc_delete_selected(sc))
    {
        ui_cart_process_delete();
    }
    else if (sc->tab_selected_doc >= 0)
    {
        ui_doc_t *d = &sc->docs[sc->tab_selected_doc];
        d->expanded = !d->expanded;

        /* Высота документа изменилась ? пересчитать её и перерисовать,
         * а если раскрытый не помещается ? прокрутить. */
        ui_cart_ensure_visible();
        ui_cart_redraw_all();
    }

    printf("ui_cart_process_enter end\n");
}

void ui_cart_process_space(bool ctrl)
{
    ui_subcart_t *sc = ui_sel_subcart;
    if (sc == NULL)
    {
        return;
    }
    
    if (sc->tab_selected_doc < 0)
        return;
    
    ui_doc_t *d = &sc->docs[sc->tab_selected_doc];
    
    cart_toggle_document(sc, d, ctrl);
    ui_cart_redraw_all();
}


bool cart_process(const struct kbd_event *_e) {
	struct kbd_event e = *_e;

	if (e.key == KEY_CAPS && e.pressed && !e.repeated) {
		if (kbd_lang_ex == lng_rus)
			kbd_lang_ex = lng_lat;
		else
			kbd_lang_ex = lng_rus;
	}

	e.ch = kbd_get_char_ex(e.key);

	if (e.pressed) {
	    printf("cart_process: e.key: %d\n", e.key);
	
        switch (e.key) {
            case KEY_ESCAPE:
                return 0;

            /* Документы вверх/вниз */
            case KEY_UP:
                ui_cart_doc_select_prev();
                break;
            case KEY_DOWN:
                ui_cart_doc_select_next();
                break;

            /* Tab / Left / Right ? документ ? кнопки */
            case KEY_TAB:
            case KEY_RIGHT:
                ui_cart_tab_select_next();
                break;
            case KEY_LEFT:
                ui_cart_tab_select_prev();
                break;

            case KEY_SPACE:
                ui_cart_process_space((e.shift_state & SHIFT_CTRL) != 0);
                break;
            case KEY_ENTER:
                ui_cart_process_enter();
                break;

            /* Подкорзины */
            case KEY_PGDN:
                if ((e.shift_state & SHIFT_CTRL) != 0)
                    ui_cart_move_subcart(false);        /* Ctrl+PgDn ? вниз */
                else
                    ui_select_next_subcart(false);      /* PgDn ? к след. подкорзине */
                break;

            case KEY_PGUP:
                if ((e.shift_state & SHIFT_CTRL) != 0)
                    ui_cart_move_subcart(true);         /* Ctrl+PgUp ? вверх */
                else
                    ui_select_prev_subcart(false);      /* PgUp ? к пред. подкорзине */
                break;            
        }
    }

	return 1;
}

static bool in_print_state(D *d)
{
    for (list_item_t *li = d->related.head; li != NULL; li = li->next)
    {
        K *k = LIST_ITEM(li, K);
        
        if (k->print_state == PRINT_STATE_PRINTING)
        {
            return true;
        }
    }
    
    return false;
}

static bool in_bank_process_state(D *d)
{
    return d->k->bank_state != BANK_STATE_NONE;
}

static bool in_check_state(D *d)
{
    return d->k->check_state;
}

/*
 * true, если в корзине есть документы, ожидающие печати
 * (bank_state == BANK_STATE_SUCCESS), либо идёт формирование чека.
 *
 * Пока такие документы есть, менять выделение и порядок подкорзин
 * нельзя: сначала нужно напечатать предназначенные для печати
 * документы. Это включает и застрявший случай, когда печать
 * сорвалась до current_cheque_begin()  тогда current_cheque_active()
 * уже false, но bank_state у оплаченных документов остался SUCCESS.
 */
bool cart_has_docs_pending_printing(void)
{
    if (ui_cart == NULL)
        return false;

    if (current_cheque_active())
        return true;

    for (int i = 0; i < ui_cart->subcart_count; i++) {
        ui_subcart_t *sc = &ui_cart->subcarts[i];
        for (int j = 0; j < sc->doc_count; j++) {
            D *d = sc->docs[j].val;
            if (d == NULL)
                continue;
            if (in_print_state(d))
                return true;
            for (list_item_t *li = d->related.head; li; li = li->next) {
                K *k = LIST_ITEM(li, K);
                if (k->bank_state == BANK_STATE_SUCCESS)
                    return true;
            }
        }
    }

    return false;
}

void get_doc_selection(list_t* sel)
{
    for (int i = 0; i < ui_cart->subcart_count; i++)
    {
        ui_subcart_t *sc = &ui_cart->subcarts[i];

        /* --- Приоритет 1: документы в состоянии PRINTING ---------------
         * Если в этой подкорзине есть хоть один такой, выделяем только
         * её и выходим. Смысл: обрабатывать имеет смысл лишь ту
         * подкорзину, где реально есть что печатать/откатывать. */
        for (int j = 0; j < sc->doc_count; j++)
        {
            ui_doc_t *d = &sc->docs[j];
            if (in_print_state(d->val))
                list_add(sel, d->val);
        }
        if (sel->count > 0)
            return;

        /* --- Приоритет 2: документы в процессе банковской операции --- */
        for (int j = 0; j < sc->doc_count; j++)
        {
            ui_doc_t *d = &sc->docs[j];
            if (in_bank_process_state(d->val) || in_check_state(d->val))
                list_add(sel, d->val);
        }
        if (sel->count > 0)
            return;

        /* --- Приоритет 3: обычные документы -------------------------- */
        for (int j = 0; j < sc->doc_count; j++)
        {
            ui_doc_t *d = &sc->docs[j];

            if (d->val->k->u.s != NULL)
                continue;   /* незавершённое переоформление не выделяем */

            if (d->val->group != NULL && d->val->group->count > 0)
            {
                /* Сколько членов группы лежит ИМЕННО в этой подкорзине.
                 * Глобальный group->count сюда не годится: остальные
                 * члены могут быть в других подкорзинах, и мы их
                 * в этот чек всё равно не включим. */
                int group_in_sc = 0;
                for (int k = 0; k < sc->doc_count; k++) {
                    D *v = sc->docs[k].val;
                    for (list_item_t *li = d->val->group->head;
                         li; li = li->next) {
                        if (li->obj == v) { group_in_sc++; break; }
                    }
                }
                if (group_in_sc <= 0)
                    group_in_sc = 1;   /* сам d */

                if (sel->count + group_in_sc > MAX_DOCS)
                    break;

                /* Добавляем ТОЛЬКО тех членов группы, которые
                 * находятся в текущей подкорзине. Чужие  пропускаем. */
                for (int k = 0; k < sc->doc_count; k++) {
                    D *v = sc->docs[k].val;
                    for (list_item_t *li = d->val->group->head;
                         li; li = li->next) {
                        if (li->obj == v) {
                            list_add_if_not_exist(sel, v);
                            break;
                        }
                    }
                }
            }
            else
            {
                if (sel->count > MAX_DOCS)
                    break;
                list_add_if_not_exist(sel, d->val);
            }

            if (d->val->k->c != 0 || sc->val->type == 'F')
                break;
        }
    }
}

int get_unprocessed_non_cash_annulment_invoice()
{
    int ret = 0;
    LIST_INIT(cancel_non_cash_items, NULL);
    LIST_INIT(non_cash_items, NULL);
    
    for (int i = 0; i < ui_cart->subcart_count; i++)
    {
        ui_subcart_t *sc = &ui_cart->subcarts[i];
     
        if (sc->val->type == CANCEL_NON_CASH_ITEMS)
        {
            ui_subcart_get_all_k(sc, &cancel_non_cash_items);
        }

        if (sc->val->type == NON_CASH_ITEMS)
        {
            ui_subcart_get_all_k(sc, &non_cash_items);
        }
        
        if (ui_subcart_items_disabled(sc))
        {
            goto LOut;
        }        
    }
    
    for (list_item_t *li = cancel_non_cash_items.head; li; li = li->next)
    {
        K *cancel_non_cash_k = LIST_ITEM(li, K);
        for (list_item_t *li1 = non_cash_items.head; li1; li1 = li1->next)
        {
            K *non_cash_k = LIST_ITEM(li1, K);
            
            if (doc_no_compare(&cancel_non_cash_k->d, &non_cash_k->d) == 0 &&
                K_calc_total_sum(cancel_non_cash_k) == K_calc_total_sum(non_cash_k))
            {
                ret = cancel_non_cash_k->c;
                goto LOut;
            }
        }
    }
LOut:    
    
    list_clear(&cancel_non_cash_items);
    list_clear(&non_cash_items);
    
    return ret;
}

typedef struct
{
    ui_subcart_t *sc;
    list_t dlist;
    list_t klist;
    list_t klist_by_p[2];
    uint8_t p;
    S sum;    
    bool has_unprocessed_bank_op;
    bool has_y;
    K *main_k;
} selected_docs_t;

void free_selected_docs(selected_docs_t *sd)
{
    list_clear(&sd->dlist);
    list_clear(&sd->klist);
    list_clear(&sd->klist_by_p[0]);
    list_clear(&sd->klist_by_p[1]);
}

void get_selected_docs(selected_docs_t* sd)
{
    ui_subcart_t *sc = ui_sel_subcart;
    if (sc == NULL)
        return;

    sd->sc = sc;
    sd->main_k = NULL;
    sd->p = 0;

    /* --- 1. Найти главный K первого выделенного D --- */
    for (size_t i = 0; i < sc->doc_count; i++) {
        ui_doc_t *d = &sc->docs[i];
        if (!d->selected || d->val == NULL || d->val->k == NULL)
            continue;
        sd->main_k = d->val->k;
        sd->p = K_effective_lp(sd->main_k);
        break;
    }

    uint8_t main_eff = sd->main_k ? K_effective_lp(sd->main_k) : 1;

    /* --- 2. Разложить related по бакетам:
     *     [0] = минусы (противоположный главному знак),
     *     [1] = плюсы (главный + подчинённые с тем же знаком) */
    for (size_t i = 0; i < sc->doc_count; i++) {
        ui_doc_t *d = &sc->docs[i];
        if (!d->selected)
            continue;

        D *doc = d->val;
        list_add(&sd->dlist, doc);

        for (list_item_t *li = doc->related.head; li; li = li->next) {
            K *k = LIST_ITEM(li, K);
            uint8_t eff = K_effective_lp(k);
            int index = (eff == main_eff) ? 1 : 0;

            list_add(&sd->klist_by_p[index], k);
            list_add(&sd->klist, k);
            K_add_sum(sd->p, k, &sd->sum);

            if (k->bank_state != BANK_STATE_SUCCESS)
                sd->has_unprocessed_bank_op = true;

            if (k->y != NULL)
                sd->has_y = true;
        }
    }
}

void process_print_docs(selected_docs_t* sd, bool phone_prompted);

typedef struct 
{
    int order_id;
    int64_t primary_sum;
    int64_t secondary_sum;
    int64_t amount;
    char *ords;
    bool is_fast_payment;
    bool in_check_state;
    char rfnd_info[128];
} bank_items_t;

bank_items_t *get_bank_items(list_t *sel)
{
    bank_items_t *r = calloc(1, sizeof(bank_items_t));
    if (r == NULL)
        return NULL;

    size_t ords_capacity = 128;
    char *ords = malloc(ords_capacity + 1);
    if (ords == NULL) {
        free(r);
        return NULL;
    }
    size_t ords_len = 0;
    ords[0] = 0;

    for (list_item_t *li = sel->head; li; li = li->next)
    {
        D *d = LIST_ITEM(li, D);

        /* В C# здесь все элементы уже отфильтрованы K.Y != null.
         * Здесь фильтруем на месте, чтобы не падать. */
        if (d->k->y == NULL)
            continue;

        if (r->order_id == 0 && d->name && strcmp(d->name, "ВСПП") != 0)
        {
            r->order_id = d->k->y->req_id;
        }

        r->is_fast_payment = d->k->y->op == '*';

        int64_t sum = 0;
        uint8_t d_lp = K_effective_lp(d->k);
        for (list_item_t *li1 = d->related.head; li1; li1 = li1->next)
        {
            K *k = LIST_ITEM(li1, K);
            int64_t s = K_calc_total_sum(k);
            if (d_lp != K_effective_lp(k))
                s = -s;

            sum += s;

            if (k->check_state)
                r->in_check_state = true;
        }

        r->amount += sum;

        if (d->name && strcmp(d->name, "ВОЗВРАТ") == 0)
        {
            if (d->k->v == 1)
                r->primary_sum += sum;
            else if (d->k->v == 2)
                r->secondary_sum += sum;
        }

        /* Паддинг нулями до 14 символов, как .PadLeft(14, '0') в C#. */
        char doc_buf[15];
        const char *doc_s = d->k->d.s ? d->k->d.s : "";
        size_t slen = strlen(doc_s);
        if (slen <= 14) {
            memset(doc_buf, '0', 14);
            memcpy(doc_buf + 14 - slen, doc_s, slen);
        } else {
            memcpy(doc_buf, doc_s + slen - 14, 14);
        }
        doc_buf[14] = 0;

        char buf[64];
        int len = snprintf(buf, sizeof(buf), "%s/%ld;", doc_buf, (long)sum);
        if (len < 0)
            continue;

        /* Расширяем буфер, пока не хватит (с запасом на NULL). */
        while (ords_len + (size_t)len + 1 > ords_capacity) {
            size_t new_cap = ords_capacity + 128;
            char *tmp = realloc(ords, new_cap + 1);
            if (tmp == NULL) {
                free(ords);
                free(r);
                return NULL;
            }
            ords = tmp;
            ords_capacity = new_cap;
        }

        memcpy(ords + ords_len, buf, len);
        ords_len += len;
        ords[ords_len] = 0;
    }

    r->ords = ords;

    /* Найти первый документ с Y ? как C# Where(d => d.K.Y != null). */
    D *first_with_y = NULL;
    for (list_item_t *li = sel->head; li; li = li->next) {
        D *d = LIST_ITEM(li, D);
        if (d->k->y != NULL) {
            first_with_y = d;
            break;
        }
    }

    if (first_with_y != NULL)
    {
        const char *term_id = first_with_y->k->y->term_id;
        int term_len = term_id ? strlen(term_id) : 0;
        if (term_len >= 4)
        {
            uint8_t railway_code = term_id[3];

            snprintf(r->rfnd_info, sizeof(r->rfnd_info),
                "PAKOSN/%02x/%ld;PAKPVD/%02x/%ld\x1dINN:%ld",
                railway_code, (long)r->primary_sum,
                railway_code, (long)r->secondary_sum,
                (long)user_inn);
        }
    }

    return r;
}

void free_bank_items(bank_items_t *items)
{
    if (items == NULL)
        return;
    free(items->ords);
    free(items);
}

__attribute__((unused)) 
void process_other_items(__attribute__((unused)) selected_docs_t *sd)
{
    if (message_box("Предупреждение",
            "ВНИМАНИЕ! Вы хотите УДАЛИТЬ выделенные документы БЕЗ проведения операций по ним?",
            dlg_yes_no, 0, al_center) == DLG_BTN_YES)
    {
        ui_cart_redraw_all();
        kbd_flush_queue();
        if (message_box("Предупреждение",
            "ВНИМАНИЕ! Подтвердите еще раз, что Вы действительно хотите УДАЛИТЬ выделенные документы БЕЗ проведения операций по ним?\nЭто необратимая операция.",
            dlg_yes_no, 0, al_center) == DLG_BTN_YES)
        {
            AD_remove_K_list(&sd->klist);
        
            cart_build();
            ui_cart_create();
            ui_cart_redraw_all();
            return;
        }
    }
    ui_cart_redraw_all();
}

/*
 * Удаление выделенных документов из текущей подкорзины.
 *
 * Требует ДВОЙНОГО подтверждения одним и тем же диалогом ? защита от
 * случайного нажатия. Удаление выполняется только если пользователь
 * оба раза ответил ?Да?.
 */
static void ui_cart_process_delete(void)
{
    ui_subcart_t *sc = ui_sel_subcart;
    if (sc == NULL)
        return;

    /* Собираем документы, реально помеченные ?галочками? в этой подкорзине */
    selected_docs_t sd;
    memset(&sd, 0, sizeof(sd));
    get_selected_docs(&sd);

    if (sd.klist.count == 0) {
        free_selected_docs(&sd);
        message_box("Предупреждение",
            "Не выделено ни одного документа для удаления",
            dlg_yes, 0, al_center);
        ui_cart_redraw_all();
        return;
    }

    /* Не удаляем, если в подкорзине есть документы в процессе
     * банковской операции / печати / проверки. */
    if (ui_subcart_items_disabled(sc)) {
        free_selected_docs(&sd);
        message_box("Ошибка",
            "В подкорзине есть документы в процессе обработки.\n"
            "Дождитесь завершения операций и повторите удаление.",
            dlg_yes, 0, al_center);
        ui_cart_redraw_all();
        return;
    }

    /* Первое подтверждение */
    if (message_box("Предупреждение",
            "ВНИМАНИЕ!\n"
            "Вы хотите УДАЛИТЬ выделенные документы БЕЗ проведения операций по ним?",
            dlg_yes_no, 0, al_center) != DLG_BTN_YES) {
        free_selected_docs(&sd);
        ui_cart_redraw_all();
        return;
    }
    
    kbd_flush_queue();

    /* Второе подтверждение ? тем же вопросом */
    if (message_box("Предупреждение",
            "ВНИМАНИЕ!\n"
            "Подтвердите еще раз, что хотите УДАЛИТЬ выделенные документы БЕЗ проведения операций по ним?\nЭто необратимая операция.",
            dlg_yes_no, 0, al_center) != DLG_BTN_YES) {
        free_selected_docs(&sd);
        ui_cart_redraw_all();
        return;
    }

    /* Удаляем и перестраиваем корзину */
    AD_remove_K_list(&sd.klist);
    free_selected_docs(&sd);

    cart_build();
    ui_cart_create();
    ui_cart_redraw_all();
}


/*
 * Валидация значения email/телефона.
 *
 * Соответствует Utils.CheckPhoneNumberOrEmail в C#:
 *   - пустая строка / "none"    -> валидна (печатный чек);
 *   - начинается с '+'          -> телефон (проверяем, что дальше только цифры);
 *   - иначе                     -> email (один '@', не в начале и не в конце).
 */
static bool validate_phone_or_email(const char *s)
{
    if (s == NULL || s[0] == 0 || strcmp(s, "none") == 0)
        return true;

    if (s[0] == '+') {
        for (const char *p = s + 1; *p; p++)
            if (!isdigit((unsigned char)*p))
                return false;
        return s[1] != 0;
    }

    /* email */
    int at = -1, right = 0;
    for (int i = 0; s[i]; i++) {
        if (isspace((unsigned char)s[i]))
            return false;
        if (s[i] == '@') {
            if (i == 0 || at >= 0)
                return false;
            at = i;
        } else if (at > 0) {
            right++;
        }
    }
    return at > 0 && right > 0;
}

/* ID пунктов формы. Результат form_execute()  id нажатой кнопки. */
enum {
    PHONE_EMAIL_ITEM_COMBO = 1,
    PHONE_EMAIL_ITEM_ALL   = 2,
    PHONE_EMAIL_BTN_OK     = 10,
    PHONE_EMAIL_BTN_CANCEL = 11,
};

/* Копирует строку из form_data_t. Внутри data.data  char*.
 * В проекте form_get_data с what=0 для EDIT/COMBOBOX возвращает
 * указатель на строку в .data. */
static bool form_get_text(form_t *form, int id, char *out, size_t out_size)
{
    if (out_size == 0) return false;
    out[0] = 0;

    form_data_t data;
    if (!form_get_data(form, id, 0, &data))
        return false;
    if (data.data == NULL)
        return true;                    /* пустая строка */

    strncpy(out, (const char *)data.data, out_size - 1);
    out[out_size - 1] = 0;
    return true;
}


static bool show_phone_or_email_dialog(char *value, size_t value_size,
                                       bool *do_for_all,
                                       const char **variants, int variant_count)
{
    const char *ok_text = "Далее";

    static const char *apply_items[] = { "Применить к текущим выбранным документам", "Применить ко всем документам текущей подкорзины" };
    size_t apply_items_count = 2;
    char apply_value[64];
    
    strcpy(apply_value, apply_items[0]);

    bool ok = false;

    while (1) {
        form_t *form = NULL;
        
        kbd_lang_ex = lng_lat;
        
        BEGIN_FORM(form,
            "Контактные данные для отправки кассового чека в электронной форме")
            FORM_ITEM_EDIT_COMBOBOX(PHONE_EMAIL_ITEM_COMBO,
                "Телефон или e-mail:", value,
                FORM_INPUT_TYPE_TEXT, 64,
                variants, (size_t)variant_count)
            FORM_ITEM_EDIT_COMBOBOX(PHONE_EMAIL_ITEM_ALL,
                "Применение:", apply_value,
                FORM_INPUT_TYPE_TEXT, 64,
                apply_items, (size_t)apply_items_count)
            FORM_ITEM_BUTTON(PHONE_EMAIL_BTN_OK,     ok_text)
            FORM_ITEM_BUTTON(PHONE_EMAIL_BTN_CANCEL, "Отмена")
        END_FORM()
        
        int res = form_execute(form);

        /* Сначала читаем значения, потом уничтожаем форму. */
        char new_value[128];
        new_value[0] = 0;
        bool value_read = form_get_text(form, PHONE_EMAIL_ITEM_COMBO,
                                        new_value, sizeof(new_value));

        char new_value_apply[128];
        new_value_apply[0] = 0;
        int all_flag = 0;
        if (form_get_text(form, PHONE_EMAIL_ITEM_ALL,
                                        new_value_apply, sizeof(new_value_apply)))
        {
            all_flag = strcasecmp(new_value_apply, apply_items[1]) == 0;
        }


        form_destroy(form);
        form = NULL;

        if (res != PHONE_EMAIL_BTN_OK) {
            ok = false;
            break;
        }

        if (value_read)
            snprintf(value, value_size - 1, "%s", new_value);
        *do_for_all = (all_flag != 0);

        if (validate_phone_or_email(value)) {
            ok = true;
            break;
        }

        /* Невалидно  сообщаем и возвращаемся к форме с сохранённым значением. */
        message_box("Ошибка",
            "Неверное значение номера телефона или e-mail.\n"
            "Телефон должен начинаться с '+', далее только цифры.\n"
            "E-mail должен содержать ровно один '@', не в начале и не в конце.",
            dlg_yes, 0, al_center);
    }

    return ok;
}

/*
 * Установить email/телефон покупателя для подкорзины.
 *
 * Соответствует cart1.SetPhoneNumberOrEmail(subCart) в C#.
 *
 * Логика:
 *   1. Если у чека (sc->c) уже установлен pe ? ничего не спрашиваем.
 *   2. Собираем варианты из _ad->phones и _ad->emails.
 *   3. Показываем диалог.
 *   4. Устанавливаем значение в sc->c->pe.
 *      При do_for_all ? во все C в _ad->clist (или во все подкорзины).
 *   5. Введённое валидное новое значение добавляем в справочники
 *      _ad->phones / _ad->emails (без дублей).
 *
 * Возвращает false, если пользователь отказался от ввода ? тогда
 * вызывающий код должен прекратить обработку.
 */
static bool cart_set_phone_or_email(selected_docs_t *sd)
{
    if (sd == NULL || sd->sc == NULL)
        return false;

    if (sd->klist.count == 0)
        return true;   /* нечего устанавливать */

    SubCart *sc = sd->sc->val;

    /*
     * Диалог показываем КАЖДЫЙ РАЗ, независимо от того, что уже
     * установлено у K. Пользователь может подтвердить прежний выбор
     * (ОК с тем же значением) или изменить его (ОК с новым).
     *
     * Начальное значение для формы  первый непустой pe среди
     * выбранных K; если пустых нет, то первый непустой pe среди
     * всех K текущей подкорзины; иначе  пусто.
     */
    char value[128];
    value[0] = 0;

    for (list_item_t *li = sd->klist.head; li; li = li->next) {
        K *k = LIST_ITEM(li, K);
        if (k->pe && k->pe[0]) {
            strncpy(value, k->pe, sizeof(value) - 1);
            value[sizeof(value) - 1] = 0;
            break;
        }
    }
    if (value[0] == 0) {
        for (list_item_t *li = sc->documents.head; li; li = li->next) {
            D *d = LIST_ITEM(li, D);
            for (list_item_t *lj = d->related.head; lj; lj = lj->next) {
                K *k = LIST_ITEM(lj, K);
                if (k->pe && k->pe[0]) {
                    strncpy(value, k->pe, sizeof(value) - 1);
                    value[sizeof(value) - 1] = 0;
                    break;
                }
            }
            if (value[0] != 0) break;
        }
    }

    /* --- Собираем варианты для autocomplete --- */
    int phone_count = (int)_ad->phones.count;
    int email_count = (int)_ad->emails.count;
    int total = phone_count + email_count;

    const char **variants = NULL;
    if (total > 0) {
        variants = (const char **)malloc(sizeof(char *) * total);
        if (variants != NULL) {
            for (int i = 0; i < phone_count; i++)
                variants[i] = _ad->phones.values[i];
            for (int i = 0; i < email_count; i++)
                variants[phone_count + i] = _ad->emails.values[i];
        }
    }

    bool do_for_all = false;
    bool ok = show_phone_or_email_dialog(
        value, sizeof(value), &do_for_all,
        variants, total);

    free(variants);

    /* Отмена  операция прерывается, ничего не меняем. */
    if (!ok)
        return false;

    /* "" и "none"  отказ от электронной доставки (тег 1008 не пишем). */
    bool no_delivery = (value[0] == 0 || strcmp(value, "none") == 0);
    const char *stored = no_delivery ? "" : value;

    if (do_for_all) {
        /* Все K текущей подкорзины (все документы sc->documents). */
        for (list_item_t *li = sc->documents.head; li; li = li->next) {
            D *d = LIST_ITEM(li, D);
            for (list_item_t *lj = d->related.head; lj; lj = lj->next) {
                K *k = LIST_ITEM(lj, K);
                if (k->pe) free(k->pe);
                k->pe = strdup(stored);
            }
        }
    } else {
        /* Только выбранные K (для печати или банковской операции). */
        for (list_item_t *li = sd->klist.head; li; li = li->next) {
            K *k = LIST_ITEM(li, K);
            if (k->pe) free(k->pe);
            k->pe = strdup(stored);
        }
    }

    /* Пополняем справочник реальными адресами (для autocomplete). */
    if (!no_delivery) {
        if (value[0] == '+')
            string_array_add(&_ad->phones, value, true, 0);
        else
            string_array_add(&_ad->emails, value, true, 1);
        AD_save();
    }

    return true;
}
void process_non_cash_items(selected_docs_t *sd)
{
    printf("process_non_cash_items start\n");
    log_info("Обработка документов за безналичный расчёт");
    
    if (!can_show_pos())
    {
        message_box("Ошибка", "Невозможно запустить приложение ИПТ. Проверьте, что ИПТ доступен, "
		"проведена инициализация терминала и в АСУ \"Экспресс\" отправлен "
		"хотя бы один прикладной запрос.", dlg_yes, 0, al_center);
        ui_cart_redraw_all();
        log_info("Не отправлен прикладной запрос");
        return;
    }

    if (get_unprocessed_non_cash_annulment_invoice())
    {
        message_box("Ошибка",
            "НЕ ВСЕ НОМЕРА ДОКУМЕНТОВ БЛИ ПОГАШЕН. ПОГАСИТЕ ДОКУМЕНТ И ПОВТОРИТЕ ОПЕРАЦИЮ",
            dlg_yes, 0, al_center);
        ui_cart_redraw_all();
        log_info("Не все номера документов были погашены");
        return;
    }
    
    /* Как cart1.SetPhoneNumberOrEmail(subCart) в C# ? перед
     * банковской операцией для нон-кеш подкорзин. */
    if (!cart_set_phone_or_email(sd)) {
        fprintf(stderr,
            "process_non_cash_items: пользователь отменил ввод email/phone\n");
        ui_cart_redraw_all();
        log_info("Отказ установки email или телефона");
        return;
    }    
    
    log_info("Подготовка к обработке - установка временной метки для документов");
    uint8_t code = 0xa3;
    
    if (sd->sc->val->type == CANCEL_NON_CASH_ITEMS
        || sd->sc->val->type == CANCEL_REFUND_NON_CASH_ITEMS)
    {
        code = 0xa5;
    }
    else if (sd->sc->val->type == REFUND_NON_CASH_ITEMS)
    {
        code = 0xa4;
    }

    char dt[16];
    time_t t = time(NULL);
    struct tm tm = *localtime(&t);
    
    strftime(dt, sizeof(dt), "%Y%m%d%H%M%S", &tm);
    
    uint32_t invoice = 0;
    
    for (list_item_t *li = sd->dlist.head; li; li = li->next)
    {
        D *d = LIST_ITEM(li, D);
        d->k->bank_state = code;
        
        if (d->k->c != 0 && invoice == 0)
            invoice = d->k->c;
    
        if (d->k->bank_dt)
            free(d->k->bank_dt);    
        d->k->bank_dt = strdup(dt);
    }
    
    AD_save();
    log_info("Временные метки для документов установлены, запуск ИПТ");
    
    bank_items_t *bi = get_bank_items(&sd->dlist);
    
    printf("ords: %s\n", bi->ords);
    printf("rfnd_info: %s\n", bi->rfnd_info);
    
    struct pos_query_params params =
    {
        .amount = bi->amount,
        .order_id = bi->order_id,
        .invoice = invoice,
        .can_edit = false,
        .time = t,
        .ords = bi->ords,
        .type = bi->is_fast_payment ? "SBP" : NULL,
        .subtype = bi->is_fast_payment
            ? bi->in_check_state
                ? "CHECK"
                : "PAY"
            : NULL,
        .famio = cashier_get_name_alt(),
        .rfnd_info = bi->rfnd_info,
        .mtype = code
    };

    struct pos_response* resp = pos_query(&params);
   
    free_bank_items(bi);
    
    if (resp == NULL)
    {
        message_box("Ошибка", "Ошибка при работе с ИПТ. Проверьте подключение ИПТ.", dlg_yes, 0, al_center);
        ui_cart_redraw_all();
        log_info("Ошибка при работе с ИПТ");
        return;
    }

    log_info("Документы в ИПТ обработаны, запись информации об обработке в корзину и архив");
    
    if (resp->res_code == POS_QUERY_SUCCESS
        || resp->res_code == POS_QUERY_INCOMPLETED
        || resp->res_code == POS_QUERY_CHECK_SBP)
    {
        for (list_item_t *li = sd->dlist.head; li; li = li->next)
        {
            D *d = LIST_ITEM(li, D);
        
            for (list_item_t *li1 = d->related.head; li1; li1 = li1->next)
            {
                K *k = LIST_ITEM(li1, K);
            
                if (resp->res_code == POS_QUERY_SUCCESS)
                {
                    /*
                     * Номер новой квитанции присваиваем ТОЛЬКО если его
                     * ещё нет (D/E  оплата/доплата). Для C/G/F k->c уже
                     * содержит номер исходной квитанции и не должен
                     * перезаписываться.
                     */
                    bool is_new_invoice = (k->c == 0);
                    if (is_new_invoice)
                        k->c = resp->invoice;
                
                    /*
                     * Статус готово к печати выставляем для ВСЕХ типов
                     * операций, включая отмены (C/G) и возвраты (F).
                     * Раньше для C/G/F с уже заданным k->c этот блок
                     * целиком пропускался, bank_state оставался исходным
                     * (0xa4/0xa5), и UI показывал КАРТА ОТМЕНА /
                     * КАРТА ВОЗВРАТ вместо ПЕЧАТЬ ЧЕКА.
                     */
                    k->check_state = false;
                    k->bank_state = BANK_STATE_SUCCESS;
                
                    /*
                     * Архив  как и раньше, только для новых оплат.
                     * Отмены/возвраты в архив не попадают  поведение
                     * сохранено.
                     */
                    if (is_new_invoice && k->y && k->y->op != '*')
                        list_add(&_ad->archive_items, k);
                }
                /* POS_QUERY_CHECK_SBP и POS_QUERY_INCOMPLETED  поведение
                 * сохранено: состояние не меняем, CheckLastCheque разберётся. */
            
                printf("k: %p, k->c = %d, k->bank_state = %d\n", k, k->c, k->bank_state);
            }
        }
    
        AD_archive_save();
    }    
    else
    {
        for (list_item_t *li = sd->dlist.head; li; li = li->next)
        {
            D *d = LIST_ITEM(li, D);
            
            d->k->bank_state = BANK_STATE_NONE;
            
            if (resp->res_code == POS_QUERY_ERROR)
            {
                for (list_item_t *li1 = d->related.head; li1; li1 = li1->next)
                {
                    K *k = LIST_ITEM(li1, K);
                
                    k->check_state = false;
                }
            }
        }
    }
    
    AD_save();
    
    ui_cart_redraw_all();
    
    if ((code == 0xa2 && resp->res_code == POS_QUERY_SUCCESS)
        || (resp->res_code == POS_QUERY_INCOMPLETED_NOT_FOUND
            && strcmp(resp->resp_code, "007") == 0)
        || (code == 0xa1 && resp->res_code == POS_QUERY_SUCCESS))
    {
        list_clear(&_ad->archive_items);
        AD_archive_save();
    }
    log_info("Запись информации об обработке в корзину и архив завершена");
}

void process_docs()
{
    selected_docs_t sd;
    memset(&sd, 0, sizeof(sd));
    log_info("Начало обработки документов");
    log_info("Получение выбранных документов");
    get_selected_docs(&sd);
    log_info("Выбранные документы получены");
    
    char type = ui_sel_subcart->val->type;
    
    printf("process_docs start: type: %d, sd.has_unprocessed_bank_op: %d, sd.has_y: %d, sd.sum.e: %ld\n",
        type,
        sd.has_unprocessed_bank_op,
        sd.has_y,
        sd.sum.e);
        
    if ((type == NON_CASH_ITEMS
            || type == CANCEL_REFUND_NON_CASH_ITEMS
            || type == REFUND_NON_CASH_ITEMS
            || type == CANCEL_NON_CASH_ITEMS
            || type == FAST_PAYMENT_ITEMS)
            && sd.has_unprocessed_bank_op
            && sd.has_y
            && sd.sum.e > 0)
    {
        printf("process_docs: process_non_cash_items\n");
        log_info("Начало обработки безналичных документов");
        process_non_cash_items(&sd);
        log_info("Окончание обработки безналичных документов");

        /*
         * После успешной оплаты по карте  сразу печатаем чек.
         * Аналог autoProcess в Cart.SelectDocuments (C#).
         *
         * Проверяем, что после вызова POS все K выделенных
         * D перешли в BANK_STATE_SUCCESS. Только тогда печатаем:
         *   - POS_QUERY_CHECK_SBP  оставляет bank_state = NONE
         *     (это проверка СБП, а не оплата);
         *   - POS_QUERY_INCOMPLETED  оставляет исходный 0xa3/0xa4/0xa5;
         *   - ошибка  bank_state сбрасывается в NONE.
         * Во всех этих случаях all_success = false, печати не будет.
         *
         * sd.klist_by_p[0..1] уже собран в get_selected_docs();
         * process_print_docs разделит по p и распечатает
         * (если K-группа из разных p-значений).
         */
        if (sd.klist.count > 0 && !current_cheque_active()) {
            bool all_success = true;
            for (list_item_t *li = sd.klist.head; li; li = li->next) {
                K *k = LIST_ITEM(li, K);
                if (k->bank_state != BANK_STATE_SUCCESS) {
                    all_success = false;
                    break;
                }
            }
            if (all_success) {
                printf("process_docs: auto print after bank success\n");
                process_print_docs(&sd, true);
                ui_cart_redraw_all();
            }
        }
    }
    else
    {
        printf("process_docs: process_print_docs\n");
        log_info("Начало обработки документов за наличные");
        process_print_docs(&sd, false);
        log_info("Окончание обработки документов за наличные");
        ui_cart_redraw_all();
    }

    free_selected_docs(&sd);
    
    log_info("Окончание обработки документов");
    printf("process_docs end\n");
}

void set_printing_state(list_t *list, uint8_t state)
{
    for (list_item_t *i1 = list->head; i1; i1 = i1->next)
    {
        K *k = LIST_ITEM(i1, K);
		k->print_state = state;
    }
    AD_save();
}

bool need_check_last_cheque_process = false;

int check_last_cheque(void)
{
    need_check_last_cheque_process = false;
    current_cheque_state = CURRENT_CHEQUE_NONE;

    if (!_ad || !_ad->current.active)
        return 0;

    current_cheque_t *cur = &_ad->current;
    if (cur->doc_no == 0)
        return 0;

    /* --- 1. Статус ФН --- */
    struct kkt_fs_status fs_st;
    memset(&fs_st, 0, sizeof(fs_st));

    if (kkt_get_fs_status(&fs_st) != 0) {
        message_box("Ошибка",
            "ВНИМАНИЕ! В корзине ЕКФО обнаружен неподтверждённый чек.\n"
            "При проверке возникла ошибка получения статуса ККТ.\n"
            "Если вы зашли с ЭКК кассира  выйдите, вставьте карту ЭКК "
            "с административными правами, войдите в ЕКФО.\n"
            "В меню Администрирование выберите "
            "Чек с ошибкой формирования.",
            dlg_yes, 0, al_center);
        current_cheque_state = CURRENT_CHEQUE_ERROR;
        return -1;
    }

    /* --- 2. Другой ФН? --- */
    if (cur->fs_serial[0] && strcmp(cur->fs_serial, fs_st.nr) != 0) {
        char msg[512];
        snprintf(msg, sizeof(msg),
            "ВНИМАНИЕ! В корзине ЕКФО обнаружен чек, который начинал "
            "формироваться на ККТ с номером ФН \"%s\",\n"
            "но результат его формирования неизвестен.\n"
            "Для обработки нужны административные права: "
            "Администрирование  Чек с ошибкой формирования.",
            cur->fs_serial);
        message_box("Предупреждение", msg, dlg_yes, 0, al_center);
        need_check_last_cheque_process = true;
        current_cheque_state = CURRENT_CHEQUE_ERROR;
        return -1;
    }

    /* --- 3. Чек не записался в ФН  откат --- */
    if (fs_st.last_doc_nr < cur->doc_no) {
        for (size_t i = 0; i < cur->ks_docs.count; i++) {
            K *k = AD_find_k_by_doc_no(cur->ks_docs.values[i]);
            if (k && k->print_state == PRINT_STATE_PRINTING)
                k->print_state = PRINT_STATE_NONE;
        }
        for (list_item_t *li = _ad->clist.head; li; li = li->next) {
            C *c = LIST_ITEM(li, C);
            for (list_item_t *lj = c->klist.head; lj; lj = lj->next) {
                K *k = LIST_ITEM(lj, K);
                if (k->print_state == PRINT_STATE_PRINTING)
                    k->print_state = PRINT_STATE_NONE;
            }
        }
        current_cheque_end();
        AD_save();
        /* Снимок сброшен  оставляем NONE: баннер не нужен. */
        return 1;
    }

    /* --- 4. Документ есть в ФН  сравнить --- */
    const char *err = NULL;
    bool check_completed = true;
    int cmp = current_cheque_compare_document(cur->doc_no, cur, &err, &check_completed);

    if (cmp == 0) {
        char msg[512];
        const char *hint = (cur->doc_no != fs_st.last_doc_nr)
            ? "Рекомендуется отпечатать его при выполнении операции "
              "\"Документы ФН\""
            : "Рекомендуется отпечатать его командой "
              "\"Печать последнего сформированного документа\"";
        snprintf(msg, sizeof(msg),
            "ВНИМАНИЕ! В корзине ЕКФО обнаружен чек, печать которого "
            "завершилась с ошибкой.\n"
            "Данный чек был зарегистрирован в ККТ с номером %u, "
            "но, возможно, не был отпечатан.\n%s",
            (unsigned)cur->doc_no, hint);
        message_box("Предупреждение", msg, dlg_yes, 0, al_center);

        current_cheque_state = CURRENT_CHEQUE_MATCH;
        return 2;
    }

    if (cmp == 1) {
        message_box("Предупреждение",
            "ВНИМАНИЕ! В подкорзине ЕКФО обнаружен чек, формирование "
            "которого не было завершено.\n"
            "При сравнении предметов расчёта выявлено несовпадение чека "
            "в ККТ и чека в подкорзине ЕКФО.\n"
            "Для обработки нужны административные права: "
            "Администрирование  Чек с ошибкой формирования.",
            dlg_yes, 0, al_center);
        need_check_last_cheque_process = true;
        current_cheque_state = CURRENT_CHEQUE_ERROR;
        return 1;
    }

    /* cmp == -1 */
    if (err && strcmp(err, "Данный документ не является чеком") == 0) {
        message_box("Предупреждение",
            "ВНИМАНИЕ! В подкорзине ЕКФО обнаружен чек, формирование "
            "которого не было завершено.\n"
            "Документ с этим номером в ККТ не является чеком.\n"
            "Для обработки нужны административные права.",
            dlg_yes, 0, al_center);
        need_check_last_cheque_process = true;
        current_cheque_state = CURRENT_CHEQUE_ERROR;
        return 1;
    }

    if (check_completed)
        need_check_last_cheque_process = true;

    {
        char msg[512];
        snprintf(msg, sizeof(msg),
            "ВНИМАНИЕ! В подкорзине ЕКФО обнаружен чек, формирование "
            "которого не было завершено.\n%s\n"
            "Для обработки нужны административные права.",
            err ? err : "Неизвестная ошибка ККТ");
        message_box("Предупреждение", msg, dlg_yes, 0, al_center);
    }
    current_cheque_state = CURRENT_CHEQUE_ERROR;
    return 3;
}

void process_print_docs(selected_docs_t* sd, bool phone_prompted)
{
    log_info("Проверка, что нет необработанных чеков");

    if (current_cheque_active()) {
        if (current_cheque_state == CURRENT_CHEQUE_MATCH) {
            message_box("Ошибка",
                "В корзине есть чек, зарегистрированный в ККТ, но не отпечатанный.\n"
                "Отпечатайте его командой \"Печать последнего сформированного документа\".",
                dlg_yes, 0, al_center);
        } else {
            message_box("Ошибка",
                "В корзине есть незавершённый чек.\n"
                "Обработайте его через пункт меню \"Чек с ошибкой формирования\" "
                "с использованием жетона Администратора.",
                dlg_yes, 0, al_center);
        }
        log_info("Есть необработанный чек, завершаем выполнение");
        return;
    }

    ui_subcart_t *sc = ui_sel_subcart;
    if (sc == NULL)
        return;

    /*
     * Всегда спрашиваем email/телефон, кроме случая автопечати после
     * успешной оплаты по карте (phone_prompted = true): там диалог
     * уже был в process_non_cash_items.
     */
    if (!phone_prompted) {
        if (!cart_set_phone_or_email(sd)) {
            fprintf(stderr,
                "process_print_docs: отмена ввода email/phone\n");
            log_info("Отмена установки email или телефона, завершаем выполнение");
            return;
        }
    }

    log_info("Начинаем печать чеков");

    /* Всегда: сначала i=0 (минусы/подчинённые с противоположным знаком),
     * затем i=1 (плюсы/главный и подчинённые с его знаком).
     * Главный документ всегда в бакете 1  удаляется последним,
     * промежуточных сирот не возникает. */
     
    for (int i = 0; i < 2; i++) {
        list_t *list = &sd->klist_by_p[i];
        if (list->count == 0) continue;
        int n = i == 0 ? 2 : 1;

        set_printing_state(list, PRINT_STATE_PRINTING);

        log_info("Печать %d чека", n);
        bool ret = print_cheque(sc->val, list);
        log_info("Печать %d чека завершена", n);

        printf("process_print_docs: last_cheque_process_started: %d\n",
               last_cheque_process_started);

        log_info("Запись корзины после печати %d чека", n);
        if (ret) {
            AD_remove_K_list(list);
            current_cheque_end();
        } else if (last_cheque_process_started) {
            /* K остаются с PRINTING, снимок active */
        } else {
            set_printing_state(list, PRINT_STATE_NONE);
            if (current_cheque_active())
                current_cheque_end();
        }
        log_info("Запись корзины после печати %d чека завершена", n);

        if (!ret) break;
    }
    
    /* cart_build()  ОДИН раз после обработки всей выборки.
     * Это гарантирует, что между i=0 и i=1 промежуточное состояние
     * не отображается в UI и не попадает в cart_set_groups. */
    cart_build();
    ui_cart_create();
    ui_cart_redraw_all();
}

typedef void (*update_screen_func_t)(void *arg);

static bool fa_create_doc1(uint16_t doc_type, const uint8_t *pattern_footer,
		size_t pattern_footer_size, 
		bool has_email_or_phone,
		update_screen_func_t update_func, void *update_func_arg) 
{
	uint8_t status;

	fdo_suspend();
	if ((status = fd_create_doc(doc_type, pattern_footer, pattern_footer_size, has_email_or_phone,
	    after_silent_create_doc)) != 0) {
		if (status == 0x46) {
			struct kkt_last_doc_info ldi;
			uint8_t err_info[32];
			size_t err_info_len;

			//printf("#1 %d\n", doc_type);
			err_info_len = sizeof(err_info);
			status = kkt_get_last_doc_info(&ldi, err_info, &err_info_len);
			if (status != 0) {
				//printf("#2: %d\n", status);
				fd_set_error(doc_type, status, err_info, err_info_len);
			} else {
				//printf("#3: %d, %d\n", ldi.last_nr, ldi.last_printed_nr);
				if (ldi.last_nr != ldi.last_printed_nr) {
					message_box("Ошибка", "Последний сформированный документ не был напечатан.\n"
							"Для его печати в меню фискального приложения выберите пункт\n"
							"\"Печать последнего сформированного документа\"",
							dlg_yes, 0, al_center);
					fdo_resume();
					return false;
/*					if (update_func)
						update_func(update_func_arg);
					status = fd_print_last_doc(ldi.last_type);

					//printf("LD: status = %d\n", status);

					if (status != 0)
						fd_set_error(doc_type, status, err_info, err_info_len);*/
				}
			}
		}

		fdo_resume();

		if (status != 0) {
			const char *error;
			fd_get_last_error(&error);
			message_box("Ошибка", error, dlg_yes, 0, al_center);
			if (update_func)
				update_func(update_func_arg);
		} else
			return true;

		printf("status: %.2X\n", status);

/*		if (status == 0x41 || status == 0x42 || status == 0x44)
			goto LCheckLastDocNo;*/

		return false;
	}
	return true;
}

bool print_cheque(SubCart *sc, list_t *klist)
{
    size_t doc_count = 0;

    log_info("Печать чека: формирование данных для печати чека");
    
    S sum;
    K_list_calc_sum(klist, &sum);
    
    C *cheque = sc->c;
    const char *buyer_pe = klist_get_pe(klist);
    bool has_email_or_phone = (buyer_pe != NULL && buyer_pe[0] != 0);
    
	ffd_tlv_reset();

	ffd_tlv_add_string(1021, cashier_get_cashier());
	
	const char *cashier_inn = cashier_get_inn();
	if (cashier_inn[0])
		ffd_tlv_add_fixed_string(1203, cashier_inn, 12);
	ffd_tlv_add_uint8(1054, cheque->t1054);
	ffd_tlv_add_uint8(1055, cheque->t1055);
    if (has_email_or_phone) {
        ffd_tlv_add_string(1008, buyer_pe);
    }
	ffd_tlv_add_vln(1031, (uint64_t)sum.n);
	ffd_tlv_add_vln(1081, (uint64_t)sum.e);
	ffd_tlv_add_vln(1215, (uint64_t)sum.p);
	ffd_tlv_add_vln(1216, 0);
	ffd_tlv_add_vln(1217, (uint64_t)sum.b);

	char agent_phone[19+1];
	char phone[19+1];
	bool is_same_agent;
	bool attr = kkt_has_param("COMP1057WO1171");
	if (Ks_is_same_inn(klist, user_inn, agent_phone, &is_same_agent)) {
		ffd_tlv_add_uint8(1057, 1 << 6);

		if (!attr || is_same_agent) {
			get_phone(agent_phone, phone);
			ffd_tlv_add_string(1171, phone);
		}
	}

	if (_ad->t1086 != NULL) {
		ffd_tlv_stlv_begin(1084, 320);
		ffd_tlv_add_string(1085, "ТЕРМИНАЛ");
		ffd_tlv_add_string(1086, _ad->t1086);
		ffd_tlv_stlv_end();
	}

	for (list_item_t *i1 = klist->head; i1; i1 = i1->next) {
		K *k = LIST_ITEM(i1, K);
		if (doc_no_is_not_empty(&k->u)) {
		    continue;
        }
        if (k->llist.count == 0) {
            continue;
        }
		for (list_item_t *i2 = k->llist.head; i2; i2 = i2->next) {
			L *l = LIST_ITEM(i2, L);
			ffd_tlv_stlv_begin(1059, 1024);
			ffd_tlv_add_uint8(1214, l->r);
			char s1030[256];
			sprintf(s1030, "%s\n\rдокумент \xfc%s",
			    l->s ? l->s : "",
			    k->b.s ? k->b.s : "");
			ffd_tlv_add_string(1030, s1030);
			ffd_tlv_add_vln(1079, l->t);
			ffd_tlv_add_fvln(1023, 1, 0);
			if (l->n > 0)
				ffd_tlv_add_uint8(1199, l->n);
			
			if ((l->n >= 1 && l->n <= 4) || l->n >= 7) {
				printf("ADD 1198, %lld\n", (long long)l->c);
				ffd_tlv_add_vln(1198, l->c);
				printf("ADD 1200, %lld\n", (long long)l->c);
				ffd_tlv_add_vln(1200, l->c);
			}
			else {
		
				printf("NON NDS: %d\n", l->n);
		
			}
		
			if (l->i == 0) {
				// если ИНН == 0, но есть l->z, значит перевозчик не российский.
				if (l->z && l->z[0] != 0) {
					ffd_tlv_add_fixed_string(1226, "000000000000", 12);

					if (_support_1222_1224_1225)
					{
					    ffd_tlv_add_uint8(1222, 64);
				    	ffd_tlv_stlv_begin(1224, 512);
				        	ffd_tlv_add_string(1225, l->z);
				      	    if (l->h && strcmp(l->h, agent_phone) != 0) {
				        	    ffd_tlv_add_string(1171, l->h);
				        	}
				   	 	ffd_tlv_stlv_end();
					}

				}
			
			
			} else if (l->i != user_inn) {
				char inn[12+1];
				if (cheque->p > 9999999999ll)
					sprintf(inn, "%.12ld", l->i);
				else
					sprintf(inn, "%.10ld", l->i);
				ffd_tlv_add_fixed_string(1226, inn, 12);
			
				if (_support_1222_1224_1225)
				{
				    ffd_tlv_add_uint8(1222, 64);
				    ffd_tlv_stlv_begin(1224, 512);
				        ffd_tlv_add_string(1225, l->z);
				        if (l->h && strcmp(l->h, agent_phone) != 0) {
				            ffd_tlv_add_string(1171, l->h);
				        }
				    ffd_tlv_stlv_end();
				}
			}
		
			ffd_tlv_stlv_end();
		}
		doc_count++;
	}

    log_info("Печать чека: формирование данных для печати чека завершено");
	
    if (doc_count == 0) {
        log_info("Печать чека: нет документов для печати");
        return true;
    }

    log_info("Печать чека: подготовка к печати - проверки");

    /* --- 1. Спросить статус ККТ: last_doc_number и serial_number --- */
    struct kkt_fs_status fs_st;
    if (kkt_get_fs_status(&fs_st) != 0) {
        message_box("Ошибка",
            "Не удалось получить статус ККТ перед печатью.", dlg_yes, 0, al_center);
        return false;
    }
    if (fs_st.shift_state == FS_SHIFT_CLOSED) {
        message_box("Ошибка",
            "Смена не открыта. Необходимо открыть смену.", dlg_yes, 0, al_center);
        return false;
    }
    
    struct kkt_last_doc_info ldi;
    uint8_t err_info[32];
    size_t err_info_len = sizeof(err_info);

    if (kkt_get_last_doc_info(&ldi, err_info, &err_info_len) != 0) {
        message_box("Ошибка", "Ошибка получения информации о последних документах", dlg_yes, 0, al_center);
        return false;
    }
    if (ldi.last_nr != ldi.last_printed_nr) {
        message_box("Ошибка",
            "Последний сформированный документ не был напечатан.\n"
            "Для его печати выберите \"Печать последнего сформированного документа\".", dlg_yes, 0, al_center);
        return false;
    }    

    log_info("Печать чека: подготовка к печати - проверки завершены");

    log_info("Печать чека: подготовка к печати - сохраняем текущий чек");

    /* --- 2. Начать снимок current_cheque --- */
    uint32_t expected_doc_no = fs_st.last_doc_nr + 1;
    current_cheque_begin(klist,
                         cheque->t1054,
                         cheque->t1055,
                         cheque->p,
                         cheque->h ? cheque->h : "",
                         cheque->pe ? cheque->pe : "",
                         expected_doc_no,
                         fs_st.nr);

    /* --- 3. Пометить Ks как PRINTING (уже делает process_print_docs,
     *        но продублируем здесь для надёжности) --- */
    for (list_item_t *li = klist->head; li; li = li->next) {
        K *k = LIST_ITEM(li, K);
        k->print_state = PRINT_STATE_PRINTING;
    }
    AD_save();

	uint8_t* pattern_footer = NULL;
	size_t pattern_footer_size = 0;
	
    log_info("Печать чека: подготовка к печати - текущий чек сохранён");

    log_info("Печать чека: отправка на печать");

    /* --- 4. Печать --- */
    bool ok = fa_create_doc1(CHEQUE, pattern_footer, pattern_footer_size,
                             has_email_or_phone,
                             update_cheque, NULL);

    log_info("Печать чека: чек обработан");

    /* --- 5. Успех/неудача --- */
    if (ok && last_cheque_process_started) {
        /* Документ сформирован в ФН */
        current_cheque_end();
        return true;
    }

    log_info("Печать чека: завершение операции печати");

    /* Не напечатался или ошибка  снимок остаётся.
     * НЕ снимаем PRINTING, чтобы CheckLastCheque сработал
     * при следующем входе. */
    return false;
}

/* Сколько членов группы реально находится в этой подкорзине.
 * Нужно для проверки лимита 35  считать глобальный group->count
 * нельзя, потому что остальные члены лежат в других подкорзинах
 * и в текущем чеке не участвуют. */
static int cart_group_count_in_sc(ui_subcart_t *sc, list_t *group)
{
    if (sc == NULL || group == NULL)
        return 0;

    int n = 0;
    for (int j = 0; j < sc->doc_count; j++) {
        D *v = sc->docs[j].val;
        for (list_item_t *li = group->head; li; li = li->next) {
            if (li->obj == v) {
                n++;
                break;
            }
        }
    }
    return n;
}

/*
 * true, если с D нельзя снимать выделение: хотя бы один связанный K
 * уже обработан банком (bank_state == SUCCESS) и ждёт печати.
 *
 * Проверяем именно related (а не только d->k), потому что печать
 * в process_print_docs/print_cheque идёт по d->related: если хоть
 * один K из related оплачен, вся группа D подлежит печати.
 */
static bool doc_is_locked_for_deselect(D *d)
{
    if (d == NULL)
        return false;

    for (list_item_t *li = d->related.head; li; li = li->next) {
        K *k = LIST_ITEM(li, K);
        if (k->bank_state == BANK_STATE_SUCCESS)
            return true;
    }
    return false;
}

/*
 * Установить selected = value для всех членов group, КОТОРЫЕ НАХОДЯТСЯ
 * в этой подкорзине sc. Члены группы из других подкорзин не трогаем.
 *
 * Это осознанное отличие от C# (там группа размазывается по подкорзинам
 * и выделяется целиком). Но чек печатается в рамках одной подкорзины
 * (print_cheque вызывается для sc->c), поэтому перетаскивать выделение
 * через подкорзины не имеет смысла.
 */
static void cart_set_group_selected(ui_subcart_t *sc, list_t *group, bool value)
{
    if (sc == NULL || group == NULL)
        return;

    for (int j = 0; j < sc->doc_count; j++) {
        D *v = sc->docs[j].val;
        for (list_item_t *li = group->head; li; li = li->next) {
            if (li->obj == v) {
                /* Обработанные и ждущие печати документы
                 * нельзя снимать с выделения, иначе они выпадут
                 * из sd->klist и не будут напечатаны. */
                if (!value && doc_is_locked_for_deselect(v))
                    break;
                sc->docs[j].selected = value;
                break;
            }
        }
    }
}

static bool cart_toggle_document(ui_subcart_t *sc, ui_doc_t *doc, bool ctrl)
{
    if (sc == NULL || doc == NULL || ui_cart == NULL)
        return false;

    /*
     * Пока в корзине есть документы, ожидающие печати (bank_state ==
     * SUCCESS) или идёт формирование чека  менять порядок подкорзин
     * нельзя: сначала нужно напечатать предназначенные для печати
     * документы, чтобы оператор не перепутал их с новым порядком.
     */
    if (cart_has_docs_pending_printing())
        return false;

    char type = sc->val->type;

    /* ============================================================
     * Ctrl+Space  групповые операции по подкорзине.
     * ============================================================ */
    if (ctrl) {
        /*
         * Если кликнутый документ выделен  снять всё в подкорзине,
         * КРОМЕ заблокированных (bank_state == SUCCESS).
         * Заблокированные остаются выделенными, потому что ждут печати.
         */
        if (doc->selected) {
            bool changed = false;
            for (int i = 0; i < sc->doc_count; i++) {
                if (sc->docs[i].selected
                    && !doc_is_locked_for_deselect(sc->docs[i].val)) {
                    sc->docs[i].selected = false;
                    changed = true;
                }
            }
            return changed;
        }

        /* C/G: только одна квитанция. Ctrl+Space = выделить всё по
         * квитанции первого документа. Только установка, без снятия. */
        if (type == CANCEL_NON_CASH_ITEMS || type == CANCEL_REFUND_NON_CASH_ITEMS) {
            int inv = doc->val->k->c;
            if (inv == 0) {
                message_box("Предупреждение",
                    "Документ не имеет связанной квитанции. Выбор невозможен.",
                    dlg_yes, 0, al_center);
                return false;
            }
            bool changed = false;
            for (int i = 0; i < sc->doc_count; i++) {
                ui_doc_t *d = &sc->docs[i];
                if (d->val->k->c == inv && !d->selected) {
                    d->selected = true;
                    changed = true;
                }
            }
            return changed;
        }

        /* F: только в пределах одного вида (ОСН/ПВД). Установка. */
        if (type == REFUND_NON_CASH_ITEMS) {
            int v = doc->val->k->v;
            bool changed = false;
            for (int i = 0; i < sc->doc_count; i++) {
                ui_doc_t *d = &sc->docs[i];
                if (d->val->k->v == v && !d->selected) {
                    d->selected = true;
                    changed = true;
                }
            }
            return changed;
        }

        /* D/E: до лимита MAX_DOCS, группу  целиком (в пределах sc).
         * Установка, лимит считаем по числу членов группы в sc. */
        if (type == NON_CASH_ITEMS || type == FAST_PAYMENT_ITEMS) {
            int checked = 0;
            for (int i = 0; i < sc->doc_count; i++)
                if (sc->docs[i].selected) checked++;

            bool changed = false;
            for (int i = 0; i < sc->doc_count; i++) {
                ui_doc_t *d = &sc->docs[i];
                if (d->selected) continue;

                int delta;
                if (d->val->group && d->val->group->count > 0)
                    delta = cart_group_count_in_sc(sc, d->val->group);
                else
                    delta = 1;
                if (delta == 0) delta = 1;

                if (checked + delta > MAX_DOCS)
                    break;

                if (d->val->group && d->val->group->count > 0) {
                    cart_set_group_selected(sc, d->val->group, true);
                    checked = 0;
                    for (int j = 0; j < sc->doc_count; j++)
                        if (sc->docs[j].selected) checked++;
                } else {
                    d->selected = true;
                    checked++;
                }
                changed = true;
            }
            return changed;
        }

        /* A, B, H, I  без ограничений. Установка. */
        bool changed = false;
        for (int i = 0; i < sc->doc_count; i++) {
            if (!sc->docs[i].selected) {
                sc->docs[i].selected = true;
                changed = true;
            }
        }
        return changed;
    }

    /* ============================================================
     * Обычный клик (без Ctrl).
     * ============================================================ */

    /* --- C, G: одна квитанция, атомарно. --- */
    if (type == CANCEL_NON_CASH_ITEMS || type == CANCEL_REFUND_NON_CASH_ITEMS) {
        int inv = doc->val->k->c;
        if (inv == 0) {
            message_box("Предупреждение",
                "Документ не имеет связанной квитанции. Выбор невозможен.",
                dlg_yes, 0, al_center);
            return false;
        }

        if (!doc->selected) {
            /* Выделение: проверка, что не смешиваем квитанции. */
            for (int i = 0; i < sc->doc_count; i++) {
                ui_doc_t *d = &sc->docs[i];
                if (d->selected && d->val->k->c != inv) {
                    message_box("Предупреждение",
                        "Можно выбирать только документы,\n"
                        "относящиеся к одной квитанции.",
                        dlg_yes, 0, al_center);
                    return false;
                }
            }
            /* Выделяем все в этой квитанции. */
            for (int i = 0; i < sc->doc_count; i++) {
                ui_doc_t *d = &sc->docs[i];
                if (d->val->k->c == inv)
                    d->selected = true;
            }
            return true;
        }

        /*
         * Снятие. Если КЛИКНУТЫЙ документ заблокирован  сообщаем
         * и не трогаем ничего. Иначе снимаем только с незаблокированных
         * в этой квитанции (заблокированные остаются выделенными).
         */
        if (doc_is_locked_for_deselect(doc->val)) {
            message_box("Предупреждение",
                "Документ уже обработан и подлежит печати.\n"
                "Снять с него выделение нельзя, пока он не будет напечатан.",
                dlg_yes, 0, al_center);
            return false;
        }
        bool changed = false;
        for (int i = 0; i < sc->doc_count; i++) {
            ui_doc_t *d = &sc->docs[i];
            if (d->val->k->c != inv) continue;
            if (!d->selected) continue;
            if (doc_is_locked_for_deselect(d->val)) continue;
            d->selected = false;
            changed = true;
        }
        return changed;
    }

    /* --- F: не смешивать ОСН и ПВД; группа  в пределах sc. --- */
    if (type == REFUND_NON_CASH_ITEMS) {
        if (!doc->selected) {
            int v = doc->val->k->v;

            for (int i = 0; i < sc->doc_count; i++) {
                ui_doc_t *d = &sc->docs[i];
                if (d->selected && d->val->k->v != v) {
                    message_box("Предупреждение",
                        "Нельзя одновременно выбирать документы ОСН и ПВД\n"
                        "в подкорзине \"КАРТА ВОЗВРАТ\".",
                        dlg_yes, 0, al_center);
                    return false;
                }
            }

            if (doc->val->group && doc->val->group->count > 0) {
                for (list_item_t *li = doc->val->group->head; li; li = li->next) {
                    D *gd = LIST_ITEM(li, D);
                    if (gd->k->v != v) {
                        message_box("Предупреждение",
                            "Документы в группе имеют разный вид деятельности (ОСН/ПВД).",
                            dlg_yes, 0, al_center);
                        return false;
                    }
                }
            }

            if (doc->val->group && doc->val->group->count > 0)
                cart_set_group_selected(sc, doc->val->group, true);
            else
                doc->selected = true;
            return true;
        }

        /* Снятие: проверка блокировки. */
        if (doc_is_locked_for_deselect(doc->val)) {
            message_box("Предупреждение",
                "Документ уже обработан и подлежит печати.\n"
                "Снять с него выделение нельзя, пока он не будет напечатан.",
                dlg_yes, 0, al_center);
            return false;
        }
        if (doc->val->group && doc->val->group->count > 0)
            cart_set_group_selected(sc, doc->val->group, false);
        else
            doc->selected = false;
        return true;
    }

    /* --- D, E: лимит 35, группа  в пределах sc. --- */
    if (type == NON_CASH_ITEMS || type == FAST_PAYMENT_ITEMS) {
        if (!doc->selected) {
            int delta;
            if (doc->val->group && doc->val->group->count > 0)
                delta = cart_group_count_in_sc(sc, doc->val->group);
            else
                delta = 1;
            if (delta == 0) delta = 1;

            int checked = 0;
            for (int i = 0; i < sc->doc_count; i++)
                if (sc->docs[i].selected) checked++;

            if (checked + delta > MAX_DOCS) {
                message_box("Предупреждение",
                    "Нельзя добавить дополнительные документы:\n"
                    "будет превышен лимит 35.",
                    dlg_yes, 0, al_center);
                return false;
            }
            if (doc->val->group && doc->val->group->count > 0)
                cart_set_group_selected(sc, doc->val->group, true);
            else
                doc->selected = true;
            return true;
        }

        /* Снятие: проверка блокировки. */
        if (doc_is_locked_for_deselect(doc->val)) {
            message_box("Предупреждение",
                "Документ уже обработан и подлежит печати.\n"
                "Снять с него выделение нельзя, пока он не будет напечатан.",
                dlg_yes, 0, al_center);
            return false;
        }
        if (doc->val->group && doc->val->group->count > 0)
            cart_set_group_selected(sc, doc->val->group, false);
        else
            doc->selected = false;
        return true;
    }

    /* --- A, B, H, I  без ограничений по выбору,
     * но с запретом снимать выделение с обработанных. --- */
    if (doc->selected && doc_is_locked_for_deselect(doc->val)) {
        message_box("Предупреждение",
            "Документ уже обработан и подлежит печати.\n"
            "Снять с него выделение нельзя, пока он не будет напечатан.",
            dlg_yes, 0, al_center);
        return false;
    }
    doc->selected = !doc->selected;
    return true;
}
