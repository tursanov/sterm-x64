#ifndef _GNU_SOURCE
    #define _GNU_SOURCE
#endif

#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stdarg.h>
#include "sysdefs.h"
#include "serialize.h"
#if defined WIN32 || defined __APPLE__
#include "ad.h"
#include "express.h"
bool cashier_set_name(const char *name) {
}
#define E_KKT_ILL_ATTR	0x95
#define E_KKT_NO_ATTR	0x96
#else
#include "express.h"
#include "kkt/fd/ad.h"
#include "kkt/fd/tlv.h"
#include "kkt/kkt.h"
#include "kkt/fd/dump.h"

extern bool cashier_set_name(const char *name);


#endif

#ifdef WIN32
#define strcasecmp _stricmp
#define strdup _strdup
#endif

#define TEST_PRINT

extern void cart_init();
extern void AD_print(FILE *fd);

static time_t k_dt = 0;

#define dump_file_pos(prefix, fd)

//static int dump_file_pos(const char *prefix, int fd)
//{
//	int position = lseek(fd, 0, SEEK_CUR);
//  printf("%s: file pos: %d\n", prefix, position);
//
//	return 0;
//}

static int strcmp2(const char *s1, const char *s2) {
    if (s1 == NULL && s2 == NULL)
        return 0;
    else if (s1 == NULL && s2 != NULL)
        return -1;
    else if (s1 != NULL && s2 == NULL)
        return 1;
    else 
        return strcmp(s1, s2);
}

#define COPYSTR(s) ((s) != NULL ? strdup(s) : NULL)

static char *strcopy(char **old, char *_new)
{
	if (*old)
		free(*old);
	*old = _new != NULL ? strdup(_new) : NULL;
	return *old;
}

void doc_no_init(doc_no_t *d, const char *s) {
	d->s = COPYSTR(s);
}

void doc_no_free(doc_no_t *d) {
	if (d->s) {
		free(d->s);
		d->s = NULL;
	}
}

int doc_no_save(int fd, doc_no_t *d) {
	return save_string(fd, d->s);
}

int doc_no_load(int fd, doc_no_t *d) {
	int ret = load_string(fd, &d->s);
	return ret;
}

void doc_no_copy(doc_no_t *dst, doc_no_t *src) {
	if (dst == src)
		return;
	if (dst->s)
		free(dst->s);
	dst->s = COPYSTR(src->s);
}

int doc_no_compare(doc_no_t *d1, doc_no_t *d2) {
	return strcmp2(d1->s, d2->s);
}

int str_no_special_compare(const char *n, const char *d) {
	if (n == NULL && d == NULL)
		return 0;
	else if (n == NULL && d != NULL)
		return -1;
	else if (n != NULL && d == NULL)
		return 1;
	else {
		size_t i = 0;
		for (const char *s1 = n, *s2 = d; 1; s1++, s2++, i++) {
			char ch1 = *s1;
			char ch2 = *s2;
			if (!ch1 && ch2)
				return 1;
			else if (ch1 && !ch2)
				return -1;
			else if (!ch1 && !ch2)
				return 0;

			//((i >= 1 && i <= 3 && ch1 == '*') || ch1 == ch2
			if ((i < 1 || i > 3 || ch1 != '*') && ch1 != ch2)
				return -1;
		}
	}
}


int doc_no_special_compare(doc_no_t *n, doc_no_t *d) {
	if (n == NULL && d == NULL)
		return 0;
	else if (n == NULL && d != NULL)
		return -1;
	else if (n != NULL && d == NULL)
		return 1;
	else {
		size_t i = 0;
		for (const char *s1 = n->s, *s2 = d->s; 1; s1++, s2++, i++) {
			char ch1 = *s1;
			char ch2 = *s2;
			if (!ch1 && ch2)
				return 1;
			else if (ch1 && !ch2)
				return -1;
			else if (!ch1 && !ch2)
				return 0;

			//((i >= 1 && i <= 3 && ch1 == '*') || ch1 == ch2
			if ((i < 1 || i > 3 || ch1 != '*') && ch1 != ch2)
				return -1;
		}
	}
}

void doc_no_clear(doc_no_t *d) {
	if (d && d->s) {
		free(d->s);
		d->s = NULL;
	}
}

int64_t doc_no_to_i64(doc_no_t *d) {
	char *endp;
	return d->s ? strtoll(d->s, &endp, 10) : 0;
}

bool doc_no_is_empty(doc_no_t *d) {
	return d->s == NULL;
}


static struct bank_info *bank_info_clone(const struct bank_info *v)
{
	if (v == NULL)
		return NULL;

	struct bank_info *result = (struct bank_info *)malloc(sizeof(struct bank_info));
	*result = *v;
	return result;
}

static int bank_info_save(int fd, struct bank_info *v)
{
	size_t size = v != NULL ? sizeof(struct bank_info) : 0;
	return save_data(fd, v, size);
}

static int bank_info_load(int fd, struct bank_info **v)
{
	dump_file_pos("bank_info_load", fd);
	size_t size;
	int ret = load_data(fd, (void **)v, &size);

	//printf("bank_info_load: ret: %d, size: %ld\n", ret, size);

    return ret;
}

static bool bank_info_compare(struct bank_info *x, struct bank_info *y)
{
	if (x == NULL && y == NULL)
	{
		return true;
	}
	
	if (x != NULL && y != NULL)
	{
        return
            x->req_id == y->req_id
            && strcmp(x->term_id, y->term_id) == 0
            && x->op == y->op
            && x->repayment == y->repayment
            && x->ticket == y->ticket
            && strcmp(x->blank_nr, y->blank_nr) == 0
            && strcmp(x->prev_blank_nr, y->prev_blank_nr) == 0
            && x->amount == y->amount;
	
//		return
//	x->req_id == y->req_id
//	&& x->term_id == y->term_id
//	&& x->op == y->op
//	&& x->repayment == y->repayment
//	&& x->ticket == y->ticket
//	&& x->blank_nr == y->blank_nr
//	&& x->prev_blank_nr == y->prev_blank_nr
//	&& x->amount == y->amount;
	}

	return false;
}


L *L_create(void) {
    L *l = (L *)malloc(sizeof(L));
    memset(l, 0, sizeof(L));

    return l;
}

L* L_clone(L *l) {
	L *l1 = (L *)malloc(sizeof(L));
	memcpy(l1, l, sizeof(L));

	return l1;
}

void L_destroy(L *l) {
    if (l->s)
        free(l->s);
    if (l->h)
        free(l->h);
    if (l->z)
        free(l->z);
    free(l);
}

int L_save(intptr_t fd, L *l) {
    if (save_string(fd, l->s) < 0
			|| SAVE_INT(fd, l->p) < 0
			|| SAVE_INT(fd, l->r) < 0
			|| SAVE_INT(fd, l->t) < 0
			|| SAVE_INT(fd, l->n) < 0
			|| SAVE_INT(fd, l->c) < 0
			// V2
			|| SAVE_INT(fd, l->i) < 0
			|| save_string(fd, l->h) < 0
			|| save_string(fd, l->z) < 0)
        return -1;
    return 0;
}

L *L_load_v1(int fd) {
    L *l = L_create();
    if (load_string(fd, &l->s) < 0 ||
        LOAD_INT(fd, l->p) < 0 ||
        LOAD_INT(fd, l->r) < 0 ||
        LOAD_INT(fd, l->t) < 0 ||
        LOAD_INT(fd, l->n) < 0 ||
        LOAD_INT(fd, l->c) < 0) {
        L_destroy(l);
        return NULL;
    }
    return l;
}

L *L_load_v2(int fd) {
    L *l = L_create();
    if (load_string(fd, &l->s) < 0
			|| LOAD_INT(fd, l->p) < 0
			|| LOAD_INT(fd, l->r) < 0
			|| LOAD_INT(fd, l->t) < 0
			|| LOAD_INT(fd, l->n) < 0
			|| LOAD_INT(fd, l->c) < 0
			// V2
			|| LOAD_INT(fd, l->i) < 0
			|| load_string(fd, &l->h) < 0
			|| load_string(fd, &l->z) < 0)
	{
        L_destroy(l);
        return NULL;
    }

	dump_file_pos("L_load_v2", fd);

    return l;
}

K *K_create(void) {
    K *k = (K *)malloc(sizeof(K));
    memset(k, 0, sizeof(K));
    k->llist.delete_func = (list_item_delete_func_t)L_destroy;
    return k;
}

void K_destroy(K *k) {
    list_clear(&k->llist);
    if (k->h)
    {
        free(k->h);
    }
    if (k->t)
    {
        free(k->t);
    }
    if (k->e)
    {
        free(k->e);
    }
    if (k->z)
    {
        free(k->z);
    }

	doc_no_free(&k->d);
	doc_no_free(&k->r);
	doc_no_free(&k->n);
	doc_no_free(&k->i1);
	doc_no_free(&k->i2);
	doc_no_free(&k->i21);
	doc_no_free(&k->u);
	doc_no_free(&k->g);
	doc_no_free(&k->b);

	if (k->y)
	{
		free(k->y);
    }

    if (k->bank_dt)
    {
        free(k->bank_dt);
    }
    
    if (k->pe) {          /* NEW */
        free(k->pe);
        k->pe = NULL;
    }

	free(k);
}

bool K_addL(K *k, L* l) {
	if (list_add(&k->llist, l) == 0) {
		return true;
	}
	return false;
}

uint8_t K_lp(K *k)
{
	return k->llist.head != NULL
		? LIST_ITEM(k->llist.head, L)->p
		: 0;
}

uint8_t K_effective_lp(const K *k)
{
    uint8_t lp = K_lp((K *)k);
    if (lp != 0)
        return lp;                                /* есть L  как было */
    return (k->o == 1 || k->o == 4) ? 1 : 2;      /* O=1,4  приход; O=2,3  возврат */
}

K *K_clone(K *k, bool clone_l)
{
	K* k1 = (K*)malloc(sizeof(K));
	memset(k1, 0, sizeof(K));
	k->llist.delete_func = (list_item_delete_func_t)L_destroy;

	k1->o = k->o;			// Операция
	k1->a = k->a;
	k1->p = k->p;			// ИНН перевозчика

	k1->h = COPYSTR(k->h);	// телефон перевозчика
	k1->m = k->m;			// способ оплаты
	k1->t = COPYSTR(k->t);	// номер телефона пассажира
	k1->e = COPYSTR(k->e);	// адрес электронной посты пассажира
	k1->z = COPYSTR(k->z);	// информация о перевозчике

	doc_no_copy(&k1->d, &k->d);
	doc_no_copy(&k1->r, &k->r);
	doc_no_copy(&k1->n, &k->n);
	doc_no_copy(&k1->i1, &k->i1);
	doc_no_copy(&k1->i2, &k->i2);
	doc_no_copy(&k1->i21, &k->i21);
	doc_no_copy(&k1->u, &k->u);
	doc_no_copy(&k1->b, &k->b);
	doc_no_copy(&k1->g, &k->g);

	k1->a_flag = k->a_flag;
	k1->y = bank_info_clone(k->y);

	k1->i = k->i;
	k1->s = k->s;
	k1->c = k->c;
	k1->v = k->v;
	k1->dt = k->dt;
	k1->bank_dt = COPYSTR(k->bank_dt);
    k1->pe      = COPYSTR(k->pe);   /* NEW */

	if (clone_l)
	{
		for (list_item_t *item = k->llist.head; item != NULL; item = item->next) {
			L* l = LIST_ITEM(item, L);
			L* l1 = L_clone(l);
			list_add(&k1->llist, l1);
		}
	}

	return k1;
}

K *K_divide(K *k, uint8_t p, int64_t *sum) {
    int64_t s = 0;
    doc_no_copy(&k->g, &k->r);
    K *k1 = K_clone(k, false);
    int count = 0;
    // идём с хвоста, чтобы получить обратный порядок
    for (list_item_t *item = k->llist.tail; item != NULL; ) {
        L *l = LIST_ITEM(item, L);
        list_item_t *tmp = item;
        item = item->prev;
        if (l->p == p) {
            // вырезаем tmp из k->llist
            if (tmp->prev) tmp->prev->next = tmp->next;
            else           k->llist.head   = tmp->next;
            if (tmp->next) tmp->next->prev = tmp->prev;
            else           k->llist.tail   = tmp->prev;
            count++;
            s += l->t;
            list_add_item(&k1->llist, tmp);
        }
    }
    k->llist.count -= count;
    if (sum) *sum = s;
    return k1;
}


void K_calc_sum(K *k, S *s) {
	memset(s, 0, sizeof(*s));
	for (list_item_t *li3 = k->llist.head; li3 != NULL; li3 = li3->next) {
		L *l = LIST_ITEM(li3, L);
		switch (k->m) {
		case 1:
			s->n += l->t;
			break;
		case 2:
			s->e += l->t;
			break;
		case 3:
			s->p += l->t;
			break;
		}
		s->a += l->t;
	}
}

void K_add_sum(uint8_t p, K *k, S *s)
{
    S sk;
    
    memset(&sk, 0, sizeof(sk));
    
    if (k->u.s)
    {
        return;
    }
    
    K_calc_sum(k, &sk);
    
    if (k->a > 0)
    {
        s->b = k->a;
        switch (k->m)
        {
        case 1:
            s->n -= k->a;
            break;
        case 2:
            s->e -= k->a;
            break;
        case 3:
            s->p -= k->a;
            break;
        }
    }
    
    if (K_effective_lp(k) == p)
    {
        S_add(s, &sk);
    }
    else
    {
        S_subtract(s, &sk);
    }
}

int64_t K_calc_total_sum(K *k) {
	int64_t sum = 0;
	for (list_item_t *li3 = k->llist.head; li3 != NULL; li3 = li3->next) {
		L *l = LIST_ITEM(li3, L);
		sum += l->t;
	}
	return sum;
}

int64_t K_calc_total_sum_by_P(K *k, int p) {
	int64_t sum = 0;
	for (list_item_t *li3 = k->llist.head; li3 != NULL; li3 = li3->next) {
		L *l = LIST_ITEM(li3, L);
		if (l->p == p)
			sum += l->t;
	}
	return sum;
}

static bool L_equal(L *a, L *b) {
    return strcmp2(a->s, b->s) == 0 &&
           a->r == b->r && a->t == b->t && a->n == b->n &&
           a->c == b->c && a->i == b->i &&
           strcmp2(a->h, b->h) == 0 &&
           strcmp2(a->z, b->z) == 0;
}

bool K_equalByL(K *k1, K *k2) {
    if (k1->llist.count != k2->llist.count) return false;
    size_t n = k1->llist.count;
    if (n == 0)
        return true;
    bool *used = (bool *)calloc(n, sizeof(bool));
    if (used == NULL)
        return false;
    bool ok = true;
    for (list_item_t *i = k1->llist.head; i && ok; i = i->next) {
        L *a = LIST_ITEM(i, L);
        bool found = false;
        size_t j = 0;
        for (list_item_t *h = k2->llist.head; h; h = h->next, j++) {
            if (used[j]) continue;
            if (L_equal(a, LIST_ITEM(h, L))) {
                used[j] = true; found = true; break;
            }
        }
        if (!found) ok = false;
    }
    free(used);
    return ok;
}


int K_save(intptr_t fd, K *k) {
    if (save_list(fd, &k->llist, (list_item_func_t)L_save) < 0 ||
        SAVE_INT(fd, k->o) < 0 ||
		SAVE_INT(fd, k->a) < 0 ||
        doc_no_save(fd, &k->d) < 0 ||
		doc_no_save(fd, &k->r) < 0 ||
		doc_no_save(fd, &k->n) < 0 ||
		doc_no_save(fd, &k->i1) < 0 ||
		doc_no_save(fd, &k->i2) < 0 ||
		doc_no_save(fd, &k->i21) < 0 ||
		doc_no_save(fd, &k->u) < 0 ||
		doc_no_save(fd, &k->g) < 0 ||
		doc_no_save(fd, &k->b) < 0 ||
		SAVE_INT(fd, k->p) < 0 ||
        save_string(fd, k->h) < 0 ||
        SAVE_INT(fd, k->m) < 0 ||
        save_string(fd, k->t) < 0 ||
        save_string(fd, k->e) < 0 ||
		// v2
        save_string(fd, k->z) < 0 ||
		SAVE_INT(fd, k->a_flag) < 0 ||
		bank_info_save(fd, k->y) < 0 ||
		SAVE_INT(fd, k->s) < 0 ||
		SAVE_INT(fd, k->i) < 0 ||
		SAVE_INT(fd, k->in_processing_state) < 0 ||
		SAVE_INT(fd, k->c) < 0 ||
		SAVE_INT(fd, k->bank_state) < 0 ||
		SAVE_INT(fd, k->print_state) < 0 ||
		SAVE_INT(fd, k->check_state) < 0 ||
		SAVE_INT(fd, k->v) < 0 ||
		SAVE_INT(fd, k->dt) < 0 ||
		save_string(fd, k->bank_dt) < 0)
        return -1;

    return 0;
}

static void K_after_add(K *k) {
    /*int64_array_add(&_ad->docs, k->d, true);*/
    if (k->t != NULL) {
	    string_array_add(&_ad->phones, k->t, true, 0);
	}
    if (k->e != NULL) {
	    string_array_add(&_ad->emails, k->e, true, 1);
	}
}

static void K_preprocess_L(K *k)
{
	for (list_item_t *li3 = k->llist.head; li3 != NULL; li3 = li3->next)
	{
		L *l = LIST_ITEM(li3, L);
		if (l->z && l->z[0] != 0)
		{
			if (!l->h)
				l->h = strdup("+70000000000");
		}
		else 
		{
			l->i = k->p;
			strcopy(&l->h, k->h);
			strcopy(&l->z, k->z);
		}
	}
}

static void K_set_pos_data(K *k)
{
    struct bank_info b;
    ssize_t ret = get_bank_info(&b, 1);
    
    if (ret == 1)
    {
    	k->y = bank_info_clone(&b);
    }
    else
    {
        k->y = NULL;
    }
}

K *K_load_v1(int fd) {
    K *k = K_create();
    if (load_list(fd, &k->llist, (load_item_func_t)L_load_v1) < 0 ||
            LOAD_INT(fd, k->o) < 0 ||
			LOAD_INT(fd, k->a) < 0 ||
            doc_no_load(fd, &k->d) < 0 ||
			doc_no_load(fd, &k->r) < 0 ||
			doc_no_load(fd, &k->i1) < 0 ||
			doc_no_load(fd, &k->i2) < 0 ||
			doc_no_load(fd, &k->i21) < 0 ||
			doc_no_load(fd, &k->u) < 0 ||
			doc_no_load(fd, &k->b) < 0 ||
			LOAD_INT(fd, k->p) < 0 ||
            load_string(fd, &k->h) < 0 ||
            LOAD_INT(fd, k->m) < 0 ||
            load_string(fd, &k->t) < 0 ||
            load_string(fd, &k->e) < 0) {
        K_destroy(k);
        return NULL;
    }

    K_after_add(k);
    return k;
}

K *K_load_v2(int fd) {
    K *k = K_create();

	dump_file_pos("K_load_v2", fd);

	if (load_list(fd, &k->llist, (load_item_func_t)L_load_v2) < 0 ||
		LOAD_INT(fd, k->o) < 0 ||
		LOAD_INT(fd, k->a) < 0 ||
		doc_no_load(fd, &k->d) < 0 ||
		doc_no_load(fd, &k->r) < 0 ||
		doc_no_load(fd, &k->n) < 0 ||
		doc_no_load(fd, &k->i1) < 0 ||
		doc_no_load(fd, &k->i2) < 0 ||
		doc_no_load(fd, &k->i21) < 0 ||
		doc_no_load(fd, &k->u) < 0 ||
		doc_no_load(fd, &k->g) < 0 ||
		doc_no_load(fd, &k->b) < 0 ||
		LOAD_INT(fd, k->p) < 0 ||
		load_string(fd, &k->h) < 0 ||
		LOAD_INT(fd, k->m) < 0 ||
		load_string(fd, &k->t) < 0 ||
		load_string(fd, &k->e) < 0 ||
		// v2
		load_string(fd, &k->z) < 0 ||
//		dump_file_pos("K_load_v2: before load y2", fd) < 0 ||
		LOAD_INT(fd, k->a_flag) < 0 ||
		bank_info_load(fd, &k->y) < 0 ||
		LOAD_INT(fd, k->s) < 0 ||
		LOAD_INT(fd, k->i) < 0 ||
		LOAD_INT(fd, k->in_processing_state) < 0 ||
		LOAD_INT(fd, k->c) < 0 ||
		LOAD_INT(fd, k->bank_state) < 0 ||
		LOAD_INT(fd, k->print_state) < 0 ||
		LOAD_INT(fd, k->check_state) < 0 ||
		LOAD_INT(fd, k->v) < 0 ||
		LOAD_INT(fd, k->dt) < 0 ||
		load_string(fd, &k->bank_dt) < 0)
	{
		K_destroy(k);
		return NULL;
	}

    K_after_add(k);
    return k;
}

/*
 * Аналог SubCart.GetPhoneOrEMail(K[] ks) в C#:
 * возвращает общий pe, если у всех K одинаковый, иначе NULL.
 * NULL  печатать без тега 1008.
 */
const char *klist_get_pe(list_t *klist) {
    const char *result = NULL;
    bool first = true;
    for (list_item_t *li = klist->head; li; li = li->next) {
        K *k = LIST_ITEM(li, K);
        if (first) {
            result = k->pe;
            first = false;
        } else if (strcmp2(result, k->pe) != 0) {
            return NULL;
        }
    }
    return result;
}


void set_k_s(char s, K* k, K* k1, K* k2)
{
	k->s = s;

	if (k1 != NULL)
	{
		k1->s = s;
	}

	if (k2 != NULL)
	{
		k2->s = s;
	}
}

/* Реализует поведение B.MoveFirst(subBacketId) из FiscalBin.cs:
 *   - если b_o == NULL        -> b_o = subBacketId
 *   - иначе                   -> b_o = subBacketId + ";" + (токены b_o != subBacketId)
 * Пустые токены (между подряд идущими ';') игнорируются.
 */
void B_move_first(const char *subBacketId)
{
    if (subBacketId == NULL || subBacketId[0] == 0)
        return;

    size_t id_len = strlen(subBacketId);

    /* b_o ещё не задан - просто сохраняем */
    if (_ad->b_o == NULL) {
        _ad->b_o = strdup(subBacketId);
        return;
    }

    /* subBacketId уже первый - ничего не делаем */
    if (strncmp(_ad->b_o, subBacketId, id_len) == 0 &&
        (_ad->b_o[id_len] == 0 || _ad->b_o[id_len] == ';'))
    {
        return;
    }

    /* Считаем длину новой строки:
     *   len(subBacketId) + по ';' и длине для каждого токена,
     *   не равного subBacketId
     */
    size_t new_len = id_len;
    const char *p = _ad->b_o;
    while (*p) {
        while (*p == ';') p++;            /* пропускаем разделители */
        if (*p == 0) break;

        const char *start = p;
        while (*p && *p != ';') p++;
        size_t tok_len = (size_t)(p - start);

        if (!(tok_len == id_len &&
              strncmp(start, subBacketId, id_len) == 0))
        {
            new_len += 1 + tok_len;       /* ';' + токен */
        }
    }

    char *new_o = (char *)malloc(new_len + 1);
    if (new_o == NULL)
        return;                            /* при OOM оставляем как было */

    char *dst = new_o;
    memcpy(dst, subBacketId, id_len);
    dst += id_len;

    p = _ad->b_o;
    while (*p) {
        while (*p == ';') p++;
        if (*p == 0) break;

        const char *start = p;
        while (*p && *p != ';') p++;
        size_t tok_len = (size_t)(p - start);

        if (!(tok_len == id_len &&
              strncmp(start, subBacketId, id_len) == 0))
        {
            *dst++ = ';';
            memcpy(dst, start, tok_len);
            dst += tok_len;
        }
    }
    *dst = 0;

    free(_ad->b_o);
    _ad->b_o = new_o;
}


void set_k_s_mv(char s, bool moveFirst, K* k, K* k1, K* k2)
{
    set_k_s(s, k, k1, k2);
    if (moveFirst)
        B_move_first((const char[]){(char)s, 0});
}

void set_k_i(K* k, K* k1, K* k2)
{
	k->i = true;

	if (k1 != NULL)
	{
		k1->i = false;
	}

	if (k2 != NULL)
	{
		k2->i = false;
	}
}

void set_k_g(doc_no_t *doc_no, K* k, K* k1, K* k2)
{
	doc_no_copy(&k->g, doc_no);
	if (k1 != NULL)
	{
		doc_no_copy(&k1->g, doc_no);
	}

	if (k2 != NULL)
	{
		doc_no_copy(&k2->g, doc_no);
	}
}

C* C_create(void) {
    C *c = (C *)malloc(sizeof(C));
    memset(c, 0, sizeof(C));
    c->klist.delete_func = (list_item_delete_func_t)K_destroy;

    return c;
}

void C_destroy(C *c) {
    list_clear(&c->klist);
    if (c->h != NULL)
    {
        free(c->h);
    }
    if (c->pe != NULL)
    {
        free(c->pe);
    }

	int64_array_clear(&_ad->docs);
	string_array_clear(&_ad->phones);
	string_array_clear(&_ad->emails);

    for (list_item_t *i = _ad->clist.head; i != NULL; i = i->next) {
		C *c1 = LIST_ITEM(i, C);
		if (c1 != c) {
		    for (list_item_t *j = c1->klist.head; j != NULL; j = j->next) {
		    	K *k = LIST_ITEM(j, K);
		    	K_after_add(k);
		    }
		}
    }
}

bool C_addK(C *c, K *k) {
	if (list_add(&c->klist, k) == 0) {
		return true;
	}
	return false;
}

int C_save(intptr_t fd, C *c) {
    if (save_list(fd, &c->klist, (list_item_func_t)K_save) < 0 ||
            SAVE_INT(fd, c->p) < 0 ||
            save_string(fd, c->h) < 0 ||
            SAVE_INT(fd, c->t1054) < 0 ||
            SAVE_INT(fd, c->t1055) < 0 ||
            save_string(fd, c->pe) < 0)
        return -1;
    return 0;
}

C * C_load_v1(int fd) {
    C *c = C_create();
    if (load_list(fd, &c->klist, (load_item_func_t)K_load_v1) < 0 ||
            LOAD_INT(fd, c->p) < 0 ||
            load_string(fd, &c->h) < 0 ||
            LOAD_INT(fd, c->t1054) < 0 ||
            LOAD_INT(fd, c->t1055) < 0 ||
            load_string(fd, &c->pe) < 0) {
        C_destroy(c);
        return NULL;
    }
    return c;
}

C * C_load_v2(int fd) {
    C *c = C_create();
    if (load_list(fd, &c->klist, (load_item_func_t)K_load_v2) < 0 ||
            LOAD_INT(fd, c->p) < 0 ||
            load_string(fd, &c->h) < 0 ||
            LOAD_INT(fd, c->t1054) < 0 ||
            LOAD_INT(fd, c->t1055) < 0 ||
            load_string(fd, &c->pe) < 0) {
        C_destroy(c);
        return NULL;
    }
    return c;
}

bool C_is_same_inn(C *c, int64_t user_inn, char* phone, bool *is_same_inn)
{
    if (!c->klist.head)
        return false;
        
    K *first_k = NULL;
    for (list_item_t *i = c->klist.head; i; i = i->next) {
        K *kk = LIST_ITEM(i, K);
        if (kk->llist.head) { first_k = kk; break; }
    }

    if (!first_k)
        return false;
        
    L *first_l = LIST_ITEM(first_k->llist.head, L);        
    int64_t first_inn = first_l->i;

    *is_same_inn = true;
    bool phone_set = false;

    for (list_item_t *li1 = c->klist.head; li1; li1 = li1->next) {
        K *k = LIST_ITEM(li1, K);
        for (list_item_t *li2 = k->llist.head; li2; li2 = li2->next) {
            L *l = LIST_ITEM(li2, L);
            if (l->i == user_inn) return false;
            if (l->i != first_inn) *is_same_inn = false;
            if (!phone_set) {
                strcpy(phone, l->h ? l->h : "+70000000000");
                phone_set = true;
            }
        }
    }
    if (!phone_set) strcpy(phone, "+70000000000");
    return true;
}

bool Ks_is_same_inn(list_t *klist, int64_t user_inn, char* phone, bool *is_same_inn)
{
    if (!klist->head)
        return false;
        
    K *first_k = NULL;
    for (list_item_t *i = klist->head; i; i = i->next) {
        K *kk = LIST_ITEM(i, K);
        if (kk->llist.head) { first_k = kk; break; }
    }

    if (!first_k)
        return false;
        
    L *first_l = LIST_ITEM(first_k->llist.head, L);        
    int64_t first_inn = first_l->i;

    *is_same_inn = true;
    bool phone_set = false;

    for (list_item_t *li1 = klist->head; li1; li1 = li1->next) {
        K *k = LIST_ITEM(li1, K);
        for (list_item_t *li2 = k->llist.head; li2; li2 = li2->next) {
            L *l = LIST_ITEM(li2, L);
            if (l->i == user_inn) return false;
            if (l->i != first_inn) *is_same_inn = false;
            if (!phone_set) {
                strcpy(phone, l->h ? l->h : "+70000000000");
                phone_set = true;
            }
        }
    }
    if (!phone_set) strcpy(phone, "+70000000000");
    return true;
}


K *AD_find_k_by_doc_no(int64_t doc_no) {
    if (!_ad) return NULL;
    for (list_item_t *li = _ad->clist.head; li; li = li->next) {
        C *c = LIST_ITEM(li, C);
        for (list_item_t *lj = c->klist.head; lj; lj = lj->next) {
            K *k = LIST_ITEM(lj, K);
            if (doc_no_to_i64(&k->d) == doc_no)
                return k;
        }
    }
    return NULL;
}

P1 *P1_create(void) {
    P1* p1 = (P1 *)malloc(sizeof(P1));
    memset(p1, 0, sizeof(P1));
    
    return p1;
}

void P1_destroy(P1 *p1) {
    if (p1->i != NULL)
        free(p1->i);
    if (p1->p != NULL)
        free(p1->p);
    if (p1->t != NULL)
        free(p1->t);
    if (p1->c != NULL)
        free(p1->c);
    free(p1);
}

int P1_save(int fd, P1 *p1) {
    if (save_string(fd, p1->i) < 0 ||
        save_string(fd, p1->p) < 0 ||
        save_string(fd, p1->t) < 0 ||
        save_string(fd, p1->c) < 0)
        return -1;
    return 0;
}

P1* P1_load_v1(int fd) {
    P1 *p1 = P1_create();
    if (load_string(fd, &p1->i) < 0 ||
        load_string(fd, &p1->p) < 0 ||
        load_string(fd, &p1->t) < 0 ||
        load_string(fd, &p1->c) < 0)
        return NULL;
    printf("P1->i = %s\n, P1->p = %s, P1->t = %s, P1->c = %s\n",
            p1->i, p1->p, p1->t, p1->c);
    return p1;
}

P1* P1_load_v2(int fd) {
    P1 *p1 = P1_create();
    if (load_string(fd, &p1->i) < 0 ||
        load_string(fd, &p1->p) < 0 ||
        load_string(fd, &p1->t) < 0 ||
        load_string(fd, &p1->c) < 0)
        return NULL;
    printf("P1->i = %s\n, P1->p = %s, P1->t = %s, P1->c = %s\n",
            p1->i, p1->p, p1->t, p1->c);
    return p1;
}

extern D *D_create(void)
{
	D *d = malloc(sizeof(D));
	memset(d, 0, sizeof(D));

	return d;
}

extern void D_destroy(D *d)
{
	if (d->description)
		free(d->description);
	if (d->name)
		free(d->name);
	list_clear(&d->related);
	
	if (d->group != NULL)
	{
	    list_t *list = d->group;
	    for (list_item_t* li = d->group->head; li != NULL; li = li->next)
	    {
	        D *d = LIST_ITEM(li, D);
	        d->group = NULL;
	    }
	    
	    list_clear(list);
	    free(list);
    }
}

int int64_array_init(int64_array_t *array) {
#define DEFAULT_CAPACITY	32
	array->capacity = DEFAULT_CAPACITY;
	array->values = (int64_t *)malloc(array->capacity * sizeof(int64_t));
	array->count = 0;

	return array->values != NULL ? 0 : -1;
}

int int64_array_clear(int64_array_t *array) {
	array->count = 0;
	return 0;
}

int int64_array_free(int64_array_t *array) {
	if (array->values)
		free(array->values);
	array->values = NULL;
	array->capacity = array->count = 0;
	return 0;
}

int int64_array_add(int64_array_t *array, int64_t v, bool unique) {
	if (unique) {
		int64_t *p = array->values;
		for (size_t i = 0; i < array->count; i++, p++)
			if (*p == v)
				return 0;
	}
	if (array->count == array->capacity) {
		array->capacity *= 2;
		array->values = (int64_t *)realloc(array->values, array->capacity * sizeof(int64_t));
		if (array->values == NULL)
			return -1;
	}
	array->values[array->count] = v;
	array->count++;
	return 1;
}

int save_int64_array(int fd, int64_array_t *a)
{
    if (SAVE_INT(fd, (uint32_t)a->count) < 0) return -1;
    for (size_t i = 0; i < a->count; i++)
        if (SAVE_INT(fd, a->values[i]) < 0) return -1;
    return 0;
}

int load_int64_array(int fd, int64_array_t *a)
{
    uint32_t n;
    int64_array_clear(a);
    if (LOAD_INT(fd, n) < 0) return -1;
    for (uint32_t i = 0; i < n; i++) {
        int64_t v;
        if (LOAD_INT(fd, v) < 0) return -1;
        int64_array_add(a, v, false);
    }
    return 0;
}

int string_array_init(string_array_t *array) {
#define DEFAULT_CAPACITY	32
	array->capacity = DEFAULT_CAPACITY;
	array->values = (char **)malloc(array->capacity * sizeof(char *));
	array->count = 0;

	return array->values != NULL ? 0 : -1;
}

int string_array_clear(string_array_t *array) {
	for (size_t i = 0; i < array->count; i++)
		if (array->values[i])
			free(array->values[i]);
	memset(array->values, 0, sizeof(char *) * array->count);
	array->count = 0;
	return 0;
}

int string_array_free(string_array_t *array) {
	for (size_t i = 0; i < array->count; i++)
		if (array->values[i])
			free(array->values[i]);

	if (array->values)
		free(array->values);
	array->values = NULL;
	array->capacity = array->count = 0;
	return 0;
}

int string_array_add(string_array_t *array, const char *v, bool unique, int cnv) {
	if (unique) {
		char **p = array->values;
		for (size_t i = 0; i < array->count; i++, p++) {
			if (strcasecmp(*p, v) == 0)
				return 0;
		}
	}
	if (array->count == array->capacity) {
		array->capacity *= 2;
		array->values = (char **)realloc(array->values, array->capacity * sizeof(char *));
		if (array->values == NULL)
			return -1;
	}
	char *str = strdup(v);

	if (cnv != 0) {
		for (char *s = str; *s; s++) {
			if (cnv == 1)
				s[0] = tolower(s[0]);
			else
				s[0] = toupper(s[0]);
		}
	}
	array->values[array->count] = str;

	array->count++;
	return 1;
}

void S_add(S *dst, S *src)
{
    dst->a += src->a;
    dst->n += src->n;
    dst->e += src->e;
    dst->p += src->p;
    dst->b += src->b;
}

void S_subtract(S *dst, S *src)
{
    dst->a -= src->a;
    dst->n -= src->n;
    dst->e -= src->e;
    dst->p -= src->p;
    dst->b -= src->b;
}


/* Начать печать чека: сохранить снимок в AD.current.
 * ks_list  список K*, которые печатаются (уже с PrintState=Printing).
 * p, h, pe  метаданные чека.
 * doc_no, fs_serial  из запроса статуса ККТ ДО начала печати. */
void current_cheque_begin(list_t *ks_list, uint8_t t1054, uint8_t t1055,
                          uint64_t p, const char *h, const char *pe,
                          uint32_t doc_no, const char *fs_serial)
{
    current_cheque_t *cur = &_ad->current;

    int64_array_clear(&cur->ks_docs);
    free(cur->h);   cur->h   = NULL;
    free(cur->pe);  cur->pe  = NULL;

    cur->active  = true;
    cur->doc_no  = doc_no;
    cur->t1054   = t1054;
    cur->t1055   = t1055;
    cur->p       = p;
    cur->h       = h  ? strdup(h)  : NULL;
    cur->pe      = pe ? strdup(pe) : NULL;
    cur->sum_n = cur->sum_e = cur->sum_p = cur->sum_b = 0;

    if (fs_serial) {
        strncpy(cur->fs_serial, fs_serial, sizeof(cur->fs_serial)-1);
        cur->fs_serial[sizeof(cur->fs_serial)-1] = 0;
    } else {
        cur->fs_serial[0] = 0;
    }
    
    S total;
    K_list_calc_sum(ks_list, &total);
    cur->sum_n = total.n;
    cur->sum_e = total.e;
    cur->sum_p = total.p;
    cur->sum_b = total.b;
    
    for (list_item_t *li = ks_list->head; li; li = li->next) {
        K *k = LIST_ITEM(li, K);
        int64_t d = doc_no_to_i64(&k->d);
        int64_array_add(&cur->ks_docs, d, true);
    }    
    
    AD_save();
}

/* Успешная печать  забываем снимок */
void current_cheque_end(void)
{
    current_cheque_t *cur = &_ad->current;
    int64_array_clear(&cur->ks_docs);
    free(cur->h);   cur->h  = NULL;
    free(cur->pe);  cur->pe = NULL;
    cur->active = false;
    AD_save();
}

/* Откат: чек не записался в ФН (last_doc_number < doc_no).
 * Снимаем PRINTING со всех K, чистым снимок. */
void current_cheque_rollback(void)
{
    current_cheque_t *cur = &_ad->current;

    for (list_item_t *li = _ad->clist.head; li; li = li->next) {
        C *c = LIST_ITEM(li, C);
        for (list_item_t *lj = c->klist.head; lj; lj = lj->next) {
            K *k = LIST_ITEM(lj, K);
            if (k->print_state == PRINT_STATE_PRINTING) {
                /* Проверяем, входит ли в текущий снимок */
                int64_t d = doc_no_to_i64(&k->d);
                for (size_t i = 0; i < cur->ks_docs.count; i++) {
                    if (cur->ks_docs.values[i] == d) {
                        k->print_state = PRINT_STATE_NONE;
                        break;
                    }
                }
            }
        }
    }

    current_cheque_end();
}

/* Оставить в подкорзине  забываем снимок, Ks остаются с PrintState=NONE
 * (в C# они остаются с Printing, но так как CurrentCheque==NULL, проверка
 * не срабатывает. В C лучше явно снять PRINTING, чтобы оператор мог
 * работать с этими K как с обычными). */
void current_cheque_keep(void)
{
    current_cheque_t *cur = &_ad->current;

    for (list_item_t *li = _ad->clist.head; li; li = li->next) {
        C *c = LIST_ITEM(li, C);
        for (list_item_t *lj = c->klist.head; lj; lj = lj->next) {
            K *k = LIST_ITEM(lj, K);
            if (k->print_state != PRINT_STATE_PRINTING)
                continue;
            int64_t d = doc_no_to_i64(&k->d);
            for (size_t i = 0; i < cur->ks_docs.count; i++) {
                if (cur->ks_docs.values[i] == d) {
                    k->print_state = PRINT_STATE_NONE;
                    break;
                }
            }
        }
    }

    current_cheque_end();
}

void current_cheque_remove(void)
{
    current_cheque_t *cur = &_ad->current;
    LIST_INIT(to_remove, (list_item_delete_func_t)K_destroy);

    for (list_item_t *li = _ad->clist.head; li; li = li->next) {
        C *c = LIST_ITEM(li, C);
        for (list_item_t *lj = c->klist.head; lj; lj = lj->next) {
            K *k = LIST_ITEM(lj, K);
            if (k->print_state != PRINT_STATE_PRINTING)
                continue;
            int64_t d = doc_no_to_i64(&k->d);
            for (size_t i = 0; i < cur->ks_docs.count; i++) {
                if (cur->ks_docs.values[i] == d) {
                    list_add(&to_remove, k);
                    break;
                }
            }
        }
    }

    AD_remove_K_list(&to_remove);
    list_clear(&to_remove);

    current_cheque_end();
    AD_calc_sum();
    AD_save();
}

/* Есть ли активный незавершённый чек */
bool current_cheque_active(void)
{
    return _ad && _ad->current.active;
}

/* Ожидаемая запись предмета расчёта (аналог Article в CompareDocument). */
typedef struct {
    uint8_t t1214;
    char    t1030[256];     /* null-terminated копия  для удобства */
    size_t  t1030_len;      /* фактическая длина */
    uint64_t t1079;
    uint64_t t1023_value;
    uint8_t  t1023_dot;
    int     has_t1199;
    uint8_t t1199;
} cmp_article_t;

static void make_t1030(char *dst, size_t dst_size, size_t *out_len,
                       const L *l, const K *k)
{
    int n = snprintf(dst, dst_size, "%s\n\rдокумент \xfc%s",
                     l->s ? l->s : "",
                     k->b.s ? k->b.s : "");
    if (n < 0) n = 0;
    if ((size_t)n >= dst_size) n = (int)(dst_size - 1);
    if (out_len) *out_len = (size_t)n;
}

/* Извлечь ожидаемый предмет расчёта из STLV 1059 в cmp_article_t. */
static void parse_stlv_1059(cmp_article_t *a,
                            const uint8_t *stlv, size_t stlv_len)
{
    memset(a, 0, sizeof(*a));
    const uint8_t *p   = stlv;
    const uint8_t *end = stlv + stlv_len;

    while ((const uint8_t *)p + sizeof(ffd_tlv_t) <= end) {
        const ffd_tlv_t *t = (const ffd_tlv_t *)p;
        size_t total = FFD_TLV_SIZE(t);
        if ((const uint8_t *)p + total > end)
            break;

        switch (t->tag) {
        case 1214:
            if (t->length >= 1) a->t1214 = *FFD_TLV_DATA(t);
            break;
        case 1030: {
            const char *s = FFD_TLV_DATA_AS_STRING(t);
            size_t cp = t->length;
            if (cp >= sizeof(a->t1030)) cp = sizeof(a->t1030) - 1;
            memcpy(a->t1030, s, cp);
            a->t1030[cp] = 0;
            a->t1030_len = cp;
            break;
        }
        case 1079:
            a->t1079 = ffd_tlv_data_as_vln(t);
            break;
        case 1023: {
            ffd_fvln_t fv;
            if (ffd_tlv_data_as_fvln(t, &fv) == 0) {
                a->t1023_value = fv.value;
                a->t1023_dot   = fv.dot;
            }
            break;
        }
        case 1199:
            if (t->length >= 1) {
                a->has_t1199 = 1;
                a->t1199     = *FFD_TLV_DATA(t);
            }
            break;
        }
        p += total;
    }
}

static bool is_kkt_transport_error(uint8_t st)
{
    return st == KKT_STATUS_COM_ERROR
        || st == KKT_STATUS_OP_TIMEOUT
        || st == KKT_STATUS_RESP_FMT_ERROR;
}

/*
 * Аналог Utils.CompareDocument.
 *
 *   0   TLV документа в ФН совпадает с current_cheque
 *   1   несовпадение
 *  -1   ошибка (err = причина, check_completed = удалось ли дойти
 *        до фазы чтения; в C# при false не выставляется
 *        needCheckLastChequeProcess)
 */
int current_cheque_compare_document(uint32_t doc_no,
                            const current_cheque_t *cur,
                            const char **err,
                            bool *check_completed)
{
    *err = NULL;
    *check_completed = true;

    /* --- 1. Тип и длина TLV --- */
    uint16_t type = 0;
    size_t   tlv_len = 0;
    uint8_t st = kkt_get_doc_stlv(doc_no, &type, &tlv_len);
    if (st != 0) {
        *err = "Ошибка поиска документа в ФН";
        printf("Ошибка поиска документа в ФН\n");
        *check_completed = !is_kkt_transport_error(st);
        return -1;
    }
    if (type != CHEQUE) {
        *err = "Данный документ не является чеком";
        printf("Данный документ не является чеком\n");
        return -1;
    }
    if (tlv_len == 0 || tlv_len > 64 * 1024) {
        *err = "Некорректная длина TLV документа";
        printf("Некорректная длина TLV документа\n");
        *check_completed = false;
        return -1;
    }

    /* --- 2. Чтение TLV --- */
    uint8_t *data = (uint8_t *)malloc(tlv_len);
    if (!data) {
        *err = "Не хватает памяти для чтения TLV";
        printf("Не хватает памяти для чтения TLV\n");
        *check_completed = false;
        return -1;
    }

    size_t got_len = tlv_len;
    uint8_t ret = kkt_read_doc_tlv(data, &got_len);

    if (ret != 0) {
        free(data);
        *err = "Ошибка чтения TLV документа";
        printf("Ошибка чтения TLV документа\n");
        *check_completed = !is_kkt_transport_error(ret);
        return -1;
    }
    /* В C# status == 0x08 трактуется как повторите позже только
     * если len != запрошенной длины. Если len совпал  данные валидны. */
    if (got_len != tlv_len) {
        free(data);
        *err = "Не удалось прочитать TLV документа, повторите позже";
        printf("Не удалось прочитать TLV документа, повторите позже\n");
        return -1;
    }

    /* --- 3. Ожидаемые предметы расчёта из ks_docs --- */
    cmp_article_t *expected = NULL;
    size_t expected_count = 0, expected_cap = 0;

    for (size_t i = 0; i < cur->ks_docs.count; i++) {
        K *k = AD_find_k_by_doc_no(cur->ks_docs.values[i]);
        if (!k || doc_no_is_not_empty(&k->u))
            continue;                       /* U  пропускаем, как в C# */

        for (list_item_t *lj = k->llist.head; lj; lj = lj->next) {
            L *l = LIST_ITEM(lj, L);
            if (expected_count == expected_cap) {
                expected_cap = expected_cap ? expected_cap * 2 : 8;
                cmp_article_t *t = realloc(expected,
                                           expected_cap * sizeof(*t));
                if (!t) {
                    free(expected); free(data);
                    *err = "Не хватает памяти для сравнения";
                    printf("Не хватает памяти для сравнения\n");
                    *check_completed = false;
                    return -1;
                }
                expected = t;
            }
            cmp_article_t *a = &expected[expected_count++];
            memset(a, 0, sizeof(*a));
            a->t1214 = l->r;
            make_t1030(a->t1030, sizeof(a->t1030), &a->t1030_len, l, k);
            a->t1079       = (uint64_t)l->t;
            a->t1023_value = 1;             /* как в PrintCheque */
            a->t1023_dot   = 0;
            if (l->n > 0) {
                a->has_t1199 = 1;
                a->t1199     = l->n;
            }
        }
    }

    /* --- 4. Обход TLV из ККТ и сверка --- */
    int result = 0;
    size_t cur_index = 0;
    const uint8_t *p   = data;
    const uint8_t *end = data + tlv_len;

    while ((const uint8_t *)p + sizeof(ffd_tlv_t) <= end) {
        const ffd_tlv_t *t = (const ffd_tlv_t *)p;
        size_t total = FFD_TLV_SIZE(t);
        if ((const uint8_t *)p + total > end)
            break;

        switch (t->tag) {
        case 1054:
            if (t->length < 1 || cur->t1054 != *FFD_TLV_DATA(t)) {
                printf("Не совпадает t1054\n");
                result = 1; goto LOut;
            }
            break;

        case 1059: {
            if (cur_index >= expected_count) { result = 1; goto LOut; }
            cmp_article_t got;
            parse_stlv_1059(&got, FFD_TLV_DATA(t), t->length);
            cmp_article_t *e = &expected[cur_index++];

            if (e->t1214 != got.t1214
                || e->t1030_len != got.t1030_len
                || memcmp(e->t1030, got.t1030, e->t1030_len) != 0
                || e->t1079    != got.t1079
                || e->t1023_value != got.t1023_value
                || e->t1023_dot   != got.t1023_dot
                || e->has_t1199   != got.has_t1199
                || (e->has_t1199 && e->t1199 != got.t1199))
            {
                printf("Не совпадает 1059\n");
                result = 1; goto LOut;
            }
            break;
        }

        case 1031:
            if ((uint64_t)cur->sum_n != ffd_tlv_data_as_vln(t)) {
                printf("Не совпадает 1031 (чек: %lu, ккт: %lu)\n",
                    (uint64_t)cur->sum_n, ffd_tlv_data_as_vln(t));
                result = 1; goto LOut;
            }
            break;
        case 1081:
            if ((uint64_t)cur->sum_e != ffd_tlv_data_as_vln(t)) {
                printf("Не совпадает 1081\n");
                result = 1; goto LOut;
            }
            break;
        case 1215:
            if ((uint64_t)cur->sum_p != ffd_tlv_data_as_vln(t)) {
                printf("Не совпадает 1215\n");
                result = 1; goto LOut;
            }
            break;
        case 1216:
            if (0 != ffd_tlv_data_as_vln(t)) {
                printf("Не совпадает 1216\n");
                result = 1; goto LOut;
            }
            break;
        case 1217:
            if ((uint64_t)cur->sum_b != ffd_tlv_data_as_vln(t)) {
                printf("Не совпадает 1217\n");
                result = 1; goto LOut;
            }
            break;
        }

        p += total;
    }

    /* Если предметов расчёта в TLV меньше, чем мы ожидали,  несовпадение. */
    if (cur_index != expected_count)
        result = 1;
        
LOut:
    free(expected);
    free(data);
    return result;
}


AD* _ad = NULL;

int AD_create(uint8_t t1055) {
    _ad = (AD *)malloc(sizeof(AD));
    if (_ad == NULL)
        return -1;
    memset(_ad, 0, sizeof(AD));
    
	if (int64_array_init(&_ad->docs) != 0)
		return -1;
	if (string_array_init(&_ad->phones) != 0)
		return -1;
	if (string_array_init(&_ad->emails) != 0)
		return -1;

	_ad->t1055 = t1055;
    _ad->clist.delete_func = (list_item_delete_func_t)C_destroy;
	_ad->archive_items.delete_func = (list_item_delete_func_t)K_destroy;
	
    if (int64_array_init(&_ad->current.ks_docs) != 0)
        return -1;
        
    _ad->current.active = false;
    _ad->current.h = NULL;
    _ad->current.pe = NULL;

    return 0;
}

void AD_destroy() {
    list_clear(&_ad->clist);
    if (_ad->p1 != NULL)
        P1_destroy(_ad->p1);
    if (_ad->t1086 != NULL)
        free(_ad->t1086);
    int64_array_free(&_ad->docs);
    string_array_free(&_ad->phones);
    string_array_free(&_ad->emails);
	if (_ad->b_o)
		free(_ad->b_o);

    // текущий неотпечатанный чек    
    int64_array_free(&_ad->current.ks_docs);
    if (_ad->current.h)
        free(_ad->current.h);
    if (_ad->current.pe)
        free(_ad->current.pe);
        
    free(_ad);
    _ad = NULL;
}

#ifdef WIN32
#define FILE_NAME   "ad.bin"
#elif __APPLE__
#define FILE_NAME   "ad.bin"
#define ARCHIVE_FILE_NAME   "archive.bin"
#else
#define FILE_NAME   "/home/sterm/ad.bin"
#define ARCHIVE_FILE_NAME   "/home/sterm/archive.bin"
#endif

int AD_save() {
    printf("AD_save\n");

    int ret = -1;
    int fd = s_open(FILE_NAME, true);

    if (fd == -1) {
        return -1;
    }

    if (SAVE_INT(fd, (uint8_t)AD_VERSION) < 0
			|| SAVE_INT(fd, (uint8_t)(_ad->p1 != 0 ? 1 : 0)) < 0
			|| (_ad->p1 != NULL && P1_save(fd, _ad->p1) < 0)
			|| save_string(fd, _ad->t1086) < 0
			|| save_list(fd, &_ad->clist, (list_item_func_t)C_save) < 0
            || save_string(fd, _ad->b_o) < 0
            /* --- новое в v4: current_cheque --- */
            || SAVE_INT(fd, (uint8_t)(_ad->current.active ? 1 : 0)) < 0
            || (_ad->current.active &&
                    (SAVE_INT(fd, _ad->current.doc_no) < 0
                   || save_string(fd, _ad->current.fs_serial) < 0
                   || SAVE_INT(fd, _ad->current.t1054) < 0
                   || SAVE_INT(fd, _ad->current.t1055) < 0
                   || SAVE_INT(fd, _ad->current.p) < 0
                   || save_string(fd, _ad->current.h) < 0
                   || save_string(fd, _ad->current.pe) < 0
                    || SAVE_INT(fd, _ad->current.sum_n) < 0      /* NEW */
                    || SAVE_INT(fd, _ad->current.sum_e) < 0      /* NEW */
                    || SAVE_INT(fd, _ad->current.sum_p) < 0      /* NEW */
                    || SAVE_INT(fd, _ad->current.sum_b) < 0      /* NEW */
                   || save_int64_array(fd, &_ad->current.ks_docs) < 0
                    )
                )
        )
        ret = -1;
    else
        ret = 0;

    s_close(fd);

	if (_ad->archive_items.count > 0)
	{
		fd = s_open(ARCHIVE_FILE_NAME, true);

		if (save_list(fd, &_ad->archive_items, (list_item_func_t)K_save) < 0)
			ret = -1;
			
        s_close(fd);
	}

    return ret;
}

int AD_archive_save()
{
	int ret = 0;

	if (_ad->archive_items.count > 0)
	{
		int fd = s_open(ARCHIVE_FILE_NAME, true);

		if (save_list(fd, &_ad->archive_items, (list_item_func_t)K_save) < 0)
			ret = -1;

		s_close(fd);
	}

	return ret;
}

int AD_load(uint8_t t1055, bool clear) {
    if (_ad != NULL)
    {
        AD_destroy();
    }
    if (AD_create(t1055) < 0)
    {
        return -1;
    }

	cart_init();

	if (clear)
	{
		return 0;
    }

    int fd = s_open(FILE_NAME, false);
    if (fd == -1)
        return -1;
    int ret;
    uint8_t hasP1 = 0;

	if (LOAD_INT(fd, hasP1) < 0)
		ret = -1;
		
    uint8_t ver = hasP1;
		
	printf("AD version: %d\n", ver);
		
		
	if (hasP1 < 2) // 1 ????? ?????
	{
		if ((hasP1 && (_ad->p1 = P1_load_v1(fd)) == NULL) ||
			load_string(fd, &_ad->t1086) < 0 ||
			load_list(fd, &_ad->clist, (load_item_func_t)C_load_v1) < 0)
			ret = -1;
		else
			ret = 0;
	} else { // 2 ????? ?????
		if (LOAD_INT(fd, hasP1) < 0
				|| (hasP1 && (_ad->p1 = P1_load_v2(fd)) == NULL)
				|| load_string(fd, &_ad->t1086) < 0
				|| load_list(fd, &_ad->clist, (load_item_func_t)C_load_v2) < 0)
			ret = -1;
		else
			ret = 0;
			
        if (ver >= 3) {
            if (load_string(fd, &_ad->b_o) < 0)
            {
                ret = -1;
            }
        }
        
        if (ver >= 4) {
            uint8_t active = 0;
            if (LOAD_INT(fd, active) < 0) {
                ret = -1;
            } else {
                printf("current_cheque.active: %d\n", active);
                if (active) {
                    _ad->current.active = true;
                    if (LOAD_INT(fd, _ad->current.doc_no) < 0
                     || load_array_string(fd, _ad->current.fs_serial, sizeof(_ad->current.fs_serial)) < 0
                     || LOAD_INT(fd, _ad->current.t1054) < 0
                     || LOAD_INT(fd, _ad->current.t1055) < 0
                     || LOAD_INT(fd, _ad->current.p) < 0
                     || load_string(fd, &_ad->current.h) < 0
                     || load_string(fd, &_ad->current.pe) < 0
                     || LOAD_INT(fd, _ad->current.sum_n) < 0
                     || LOAD_INT(fd, _ad->current.sum_e) < 0
                     || LOAD_INT(fd, _ad->current.sum_p) < 0
                     || LOAD_INT(fd, _ad->current.sum_b) < 0                     
                     || load_int64_array(fd, &_ad->current.ks_docs) < 0)
                        ret = -1;
                }
            }
        }
	}

	AD_calc_sum();

    printf("AD_load: %d, ad.C.count: %lu, ad.docs.count: %lu\n", ret, _ad->clist.count,
    	_ad->docs.count);
    printf("ad.t1086: %s\n", _ad->t1086);

    s_close(fd);

	fd = s_open(ARCHIVE_FILE_NAME, false);
	if (fd != -1)
	{
	    struct stat st;
        if (fstat(fd, &st) == 0 && st.st_size > 0)
        {
    		if (load_list(fd, &_ad->archive_items, (load_item_func_t)K_load_v2) < 0)
    		{
    		    printf("Ошибка загрузки архива\n");
                list_clear(&_ad->archive_items);
    			ret = -1;
    		}
        }
		
		//K_list_dump(stdout, &_ad->archive_items, "archive_items", 0);
	}
	
	s_close(fd);

#ifdef TEST_PRINT
	AD_print(stdout);
#endif	

    return ret;
}

void AD_setP1(P1 *p1) {
	if (_ad->p1 != NULL)
		P1_destroy(_ad->p1);
	_ad->p1 = p1;

    if (_ad->p1 != NULL) {
        size_t l = 0;
        if (_ad->p1->i)
            l += strlen(_ad->p1->i);
        if (_ad->p1->p)
            l += strlen(_ad->p1->p);
        if (_ad->p1->t)
            l += strlen(_ad->p1->t);

		if (_ad->t1086)
			free(_ad->t1086);
        _ad->t1086 = (char *)malloc(l + 1);
        sprintf(_ad->t1086, "%s%s%s",
                _ad->p1->i ? _ad->p1->i : "",
                _ad->p1->p ? _ad->p1->p : "",
                _ad->p1->t ? _ad->p1->t : "");
    }

	AD_save();
}

int AD_delete_doc(int64_t doc) {
	int count = 0;
	for (list_item_t *li1 = _ad->clist.head; li1;) {
		C *c = LIST_ITEM(li1, C);
		li1 = li1->next;
		for (list_item_t *li2 = c->klist.head; li2;) {
			K *k = LIST_ITEM(li2, K);
			li2 = li2->next;
			if (doc_no_to_i64(&k->d) == doc) {
				list_remove(&c->klist, k);
				count++;
			}
		}
		if (c->klist.count == 0)
			list_remove(&_ad->clist, c);
	}

 //   for (list_it_t i1 = LIST_IT(&_ad->clist); !LIST_IT_END(i1); list_it_next(&i1)) {
 //       C *c = LIST_IT_OBJ(i1, C);
	//	for (list_it_t i2 = LIST_IT(&c->klist); !LIST_IT_END(i2); list_it_next(&i2)) {
	//		K *k = LIST_IT_OBJ(i2, K);
	//		if (doc_no_to_i64(&k->d) == doc) {
	//			list_it_remove(&i2);
	//			count++;
 //           }
 //       }
	//	if (c->klist.count == 0)
	//		list_it_remove(&i1);
	//}

	AD_calc_sum();

    if (count)
    {
    	AD_save();
    }
   	return count;
}

void AD_unmark_reissue_doc(int64_t doc) {
	for (list_item_t *li1 = _ad->clist.head; li1;) {
		C *c = LIST_ITEM(li1, C);
		li1 = li1->next;
		for (list_item_t *li2 = c->klist.head; li2;) {
			K *k = LIST_ITEM(li2, K);
			li2 = li2->next;
			if (doc_no_to_i64(&k->d) == doc) {
				doc_no_clear(&k->u);
				AD_save();
				AD_calc_sum();
				return;
			}
		}
	}
}

void AD_remove_C(C *c) {
	list_item_t *li = c->klist.head;
	while (li) {
		K *k = LIST_ITEM(li, K);
		li = li->next;
		if (doc_no_is_empty(&k->u))
			list_remove(&c->klist, k);
	}
	if (c->klist.count == 0)
		list_remove(&_ad->clist, c);
	else
		C_calc_sum(c);
	AD_save();
}

static bool AD_remove_K_without_calc_sum(K *k) {
	for (list_item_t *li1 = _ad->clist.head; li1;) {
		C *c = LIST_ITEM(li1, C);
		li1 = li1->next;
		for (list_item_t *li2 = c->klist.head; li2;) {
			K *k1 = LIST_ITEM(li2, K);
			li2 = li2->next;

			if (k1 == k) {
				list_remove_without_delete(&c->klist, k);
				if (c->klist.count == 0)
				{
					list_remove(&_ad->clist, c);
				}
				return true;
			}
		}
	}
	
	return false;
}

void AD_remove_K(K *k) {

    if (AD_remove_K_without_calc_sum(k))
    {
		AD_calc_sum();
        AD_save();
    }
}


void AD_remove_K_list(list_t* list)
{
    bool changed = false;
    for (list_item_t *li = list->head; li; li = li->next)
    {
    	K *k = LIST_ITEM(li, K);
        if (AD_remove_K_without_calc_sum(k))
        {
            changed = true;
        }
    }
    
    if (changed)
    {
		AD_calc_sum();
        AD_save();
    }
}


//List<K> ZsList = ArchiveItems.FindAll(x => x.C == kX.C && x != kX);

//ArchiveItems.RemoveAll(x => x == kX || ZsList.Contains(x));

C* AD_getCheque(K *k, uint8_t t1054, uint8_t t1055) {
    for (list_item_t *i = _ad->clist.head; i != NULL; i = i->next) {
        C *c = (C *)i->obj;
        if (c->p == k->p && strcmp2(c->h, k->h) == 0 && c->t1054 == t1054 && c->t1055 == t1055)
            return c;
    }
    return NULL;
}

int AD_makeCheque(K *k, doc_no_t *d, uint8_t t1054, uint8_t t1055, int64_t s) {
	//if (k->llist.count == 0)
	//	return 0;

	doc_no_copy(&k->d, d);
	k->a = s;
	C* c = AD_getCheque(k, t1054, t1055);

	if (s == 0 && doc_no_is_empty(&k->g))
	{
		k->i = false;
	}

	if (c == NULL) {
		printf("create new cheque\n");

		c = C_create();
		c->p = k->p;
		c->h = strdup(k->h);
		c->t1054 = t1054;
		c->t1055 = t1055;

		list_add(&_ad->clist, c);
	} else
		printf("cheque found\n");

	list_add(&c->klist, k);
	K_after_add(k);

	printf("AD CH: %lu\n", _ad->clist.count);

	return 0;
}

struct find_annul
{
	K *k;
	K* x;
	K* x2;
	uint8_t t1055;
	bool hasD;
	char zs_s;
	char z1s_s;
};

static int find_annul_k(intptr_t arg, K *x)
{
	struct find_annul *f = (struct find_annul *)arg;
	if (x->o == 1 && doc_no_compare(&x->i1, &f->k->i1) == 0 && x->y->op == '+' && x->y->repayment == 0)
	{
		f->x = x;
		return 0;
	}
	return 1;
}

static int change_lp(intptr_t arg __attribute__((unused)), L* l)
{
	l->p = 3 - l->p;
	return 0;
}

static int process_annul_items(intptr_t arg, K *zs)
{
	struct find_annul *f = (struct find_annul *)arg;
	if (zs->c != f->x->c)
	{
		return 1;
	}

	K* z1s = K_clone(zs, true);

	zs->bank_state = 0;
	zs->print_state = 0;
	zs->check_state = false;
	zs->o += 2;
	zs->s = f->zs_s;
	list_foreach(&zs->llist, 0, (list_item_func_t)change_lp);
	AD_makeCheque(zs, &zs->d, K_lp(zs), f->t1055, zs->a);

	z1s->s = f->z1s_s;
	z1s->c = 0;
	AD_makeCheque(z1s, &z1s->d, K_lp(z1s), f->t1055, zs->a);

	return 0;
}

int AD_makeAnnul(K *k, uint8_t o, uint8_t t1054, uint8_t t1055) {
	// для всех
	for (list_item_t *li1 = _ad->clist.head; li1;) {
		C *c = LIST_ITEM(li1, C);
		li1 = li1->next;
		if (c->p == k->p && strcmp2(c->h, k->h) == 0 && c->t1054 == t1054/* && c->t1055 == t1055*/) {
			for (list_item_t *li2 = c->klist.head; li2;) {
				K *k1 = LIST_ITEM(li2, K);
				li2 = li2->next;

				if (k1->in_processing_state)
				{
					continue;
				}

				if (doc_no_compare(&k1->i1, &k->r) == 0 && k1->m == k->m && k1->o == o) {
					if (K_equalByL(k, k1)) {
						list_remove(&c->klist, k1);
						if (c->klist.count == 0)
							list_remove(&_ad->clist, c);
						printf("Удаляем K из корзины\n");
						return 0;
					}
				}
			}
		}
	}

	if (k->m == 1)
	{
		set_k_s_mv('B', true, k, NULL, NULL);
	}
	else if (k->m == 2)
	{
		if (k->y == NULL)
		{
			set_k_s('I', k, NULL, NULL);
		}
		else
		{
			if (k->y->op != '-' || k->y->repayment != 0)
			{
				set_k_s('I', k, NULL, NULL);
			}
			else
			{
				struct find_annul f = {
					.k = k,
					.x = NULL,
					.x2 = NULL,
					.t1055 = t1055,
					.hasD = false,
					.zs_s = 'C',
					.z1s_s = 'D'
				};
				list_remove_if(&_ad->archive_items, (intptr_t)&f, (list_item_func_t)find_annul_k);

				if (f.x == NULL)
				{
					set_k_s('H', k, NULL, NULL);
				}
				else
				{
					set_k_s('C', k, NULL, NULL);
					k->c = f.x->c;
					list_remove_if(&_ad->archive_items, (intptr_t)&f, (list_item_func_t)process_annul_items);
					AD_archive_save();
				}
			}
		}
	}

	//for (list_it_t i1 = LIST_IT(&_ad->clist); !LIST_IT_END(i1); list_it_next(&i1)) {
	//    C *c = LIST_IT_OBJ(i1, C);
	//    if (c->p == k->p && strcmp2(c->h, k->h) == 0 && c->t1054 == t1054 && c->t1055 == t1055) {
	//        for (list_it_t i2 = LIST_IT(&c->klist); !LIST_IT_END(i2); list_it_next(&i2)) {
	//            K *k1 = LIST_IT_OBJ(i2, K);
	//            if (doc_no_compare(&k1->i1, &k->r) == 0 &&
	//	k1->m == k->m && k1->o == o) {
	//                if (K_equalByL(k, k1)) {
	//                    list_it_remove(&i2);
	//                    if (c->klist.count == 0) {
	//                        list_it_remove(&i1);
	//                    }
	//                    printf("Удаляем K из корзины\n");
	//		K_destroy(k);
	//		return 0;
	//	}
	//}
	//        }
	//    }
	//}
	AD_makeCheque(k, &k->r, 2, t1055, 0);
	return 0;
}

int find_annul_return_items(intptr_t arg, K *x)
{
	struct find_annul *f = (struct find_annul *)arg;
	if (x->o == 2
		&& (f->hasD
			? (doc_no_compare(&x->i2, &f->k->i2) == 0 && doc_no_compare(&x->i21, &f->k->i21) == 0)
			: (doc_no_compare(&x->i2, &f->k->i2) == 0 || doc_no_compare(&x->i21, &f->k->i21) == 0))
		&& x->y != NULL
		&& x->y->op == '-'
		&& x->y->repayment == '0')
	{
		if (K_lp(x) == 2)
		{
			f->x = x;
		}
		else if (K_lp(x) == 1)
		{
			f->x2 = x;
		}
		return 0;
	}
	return 1;
}

static int find_annul_return_items1(intptr_t arg, K *x)
{
	struct find_annul *f = (struct find_annul *)arg;
	if (x->o == 2
		&& doc_no_compare(&x->i2, &f->k->i2) == 0
		&& doc_no_compare(&x->i21, &f->k->i21) == 0
		&& x->y != NULL
		&& x->y->op == '+'
		&& x->y->repayment == 0)
	{
		if (K_lp(x) == 2)
		{
			f->x = x;
		}
		else if (K_lp(x) == 1)
		{
			f->x2 = x;
		}
		return 0;
	}
	return 1;
}

int AD_makeAnnulReturn(K *k, K *k2, uint8_t t1055, int64_t sB, int64_t tB1, int64_t tB2, bool hasD) {
	C *f = NULL;
	K *f_k = NULL;

	C *s = NULL;
	K *s_k = NULL;

	for (list_item_t *li11 = _ad->clist.head; li11; li11 = li11->next) {
		f = LIST_ITEM(li11, C);
		if (f->p == k->p && strcmp2(f->h, k->h) == 0 && f->t1054 == 2 && f->t1055 == t1055) {
			for (list_item_t *li12 = f->klist.head; li12; li12 = li12->next) {
				f_k = LIST_ITEM(li12, K);

				if (f_k->in_processing_state)
				{
					continue;
				}

				if (((!doc_no_is_empty(&k2->d) &&
					  doc_no_compare(&f_k->i2, &k->r) == 0 &&
					  doc_no_compare(&f_k->i21, &k->d) == 0) ||
					 doc_no_compare(&f_k->i2, &k->r) == 0 ||
					 doc_no_compare(&f_k->i21, &k->r) == 0) &&
					f_k->m == k->m && f_k->o == 2) {
					if (K_equalByL(k, f_k)) {
						goto L1;
					}
				}
			}
		}
	}

	f = NULL;

L1:
	if (f_k && k2 && k2->llist.head) {
		for (list_item_t *li21 = _ad->clist.head; li21; li21 = li21->next) {
			s = LIST_ITEM(li21, C);
			if (s->p == k2->p && strcmp2(s->h, k2->h) == 0 && s->t1054 == 1 && s->t1055 == t1055) {
				for (list_item_t *li22 = s->klist.head; li22; li22 = li22->next) {
					s_k = LIST_ITEM(li22, K);

					if (s_k->in_processing_state)
					{
						continue;
					}

					if (((!doc_no_is_empty(&k2->d) &&
						  doc_no_compare(&s_k->i2, &k->r) == 0 &&
						  doc_no_compare(&s_k->i21, &k->d) == 0) ||
						 doc_no_compare(&s_k->i2, &k->r) == 0 ||
						 doc_no_compare(&s_k->i21, &k->r) == 0) &&
						s_k->m == k2->m && s_k->o == 2) {
						if (K_equalByL(k2, s_k))
							goto L2;
					}
				}
			}
		}
		f = NULL;
		f_k = NULL;
	}

	s = NULL;
L2:
	if (f) {
		list_remove(&f->klist, f_k);
		if (!f->klist.count)
			list_remove(&_ad->clist, f);
		if (s) {
			list_remove(&s->klist, s_k);
			if (!s->klist.count)
				list_remove(&_ad->clist, s);
		}
	} else {
		if (k->m == 1)
		{
			if (tB1 > tB2)
			{
				set_k_s_mv('A', true, k, k2, NULL);
			}
			else
			{
				set_k_s_mv('B', true, k, k2, NULL);
			}
		}
		else if (k->m == 2)
		{
			if (k->y == NULL)
			{
				if (tB1 > tB2)
				{
					set_k_s_mv('A', true, k, k2, NULL);
				}
				else
				{
					set_k_s_mv('B', true, k, k2, NULL);
				}
			}
			else
			{
				if (k->y->op == '+' && k->y->repayment == '0')
				{
					struct find_annul fa = {
						.k = k,
						.x = NULL,
						.x2 = NULL,
						.t1055 = t1055,
						.hasD = hasD,
						.zs_s = 'G',
						.z1s_s = 'F'
					};

					list_remove_if(&_ad->archive_items, (intptr_t)&fa, (list_item_func_t)find_annul_return_items);
					bool success = fa.x != NULL
						&& (k2->llist.count > 0
							? fa.x2 != NULL && fa.x2->c == fa.x->c
							: fa.x2 == NULL);
					if (!success)
					{
						printf("far.x: %p, far.x2: %p\n", fa.x, fa.x2);
						set_k_s('H', k, k2, NULL);
					}
					else
					{
						set_k_s('G', k, k2, NULL);
						k->c = k2->c = fa.x->c;
						list_remove_if(&_ad->archive_items, (intptr_t)&fa, (list_item_func_t)process_annul_items);
						AD_archive_save();
					}
				}
				else if (k->y->op == '-' && k->y->repayment == 0)
				{
					struct find_annul fa = {
						.k = k,
						.x = NULL,
						.x2 = NULL,
						.t1055 = t1055,
						.hasD = hasD,
						.zs_s = 'C',
						.z1s_s = 'D'
					};
					list_remove_if(&_ad->archive_items, (intptr_t)&fa, (list_item_func_t)find_annul_return_items1);
					bool success = fa.x != NULL
								   && (k2->llist.count > 0
									   ? fa.x2 != NULL && fa.x2->c == fa.x->c
									   : fa.x2 == NULL);

					if (!success)
					{
						printf("far.x: %p, far.x2: %p\n", fa.x, fa.x2);
						set_k_s('H', k, k2, NULL);
					}
					else
					{
						set_k_s('C', k, k2, NULL);
						k->c = k2->c = fa.x->c;
						list_remove_if(&_ad->archive_items, (intptr_t)&fa, (list_item_func_t)process_annul_items);
						AD_archive_save();
					}
				}
				else
				{
					set_k_s('I', k, k2, NULL);
				}
			}
		}

		AD_makeCheque(k, &k->d, 1, t1055, sB);

		if (k2 && k2->llist.count > 0) {
			AD_makeCheque(k2, &k->r, 2, t1055, sB);
		}
	}
	return 0;
}

int AD_makeReissue(K *k, K *k1, uint8_t t1055, int64_t tB1, int64_t tB2, int64_t *sB1, int64_t *sB2) {
	C *g = NULL;
	K *g_x = NULL;

	for (list_item_t *li11 = _ad->clist.head; li11; li11 = li11->next) {
		g = LIST_ITEM(li11, C);
		if (g->p == k->p && strcmp2(g->h, k->h) == 0 && g->t1054 == 1 && g->t1055 == t1055) {
			for (list_item_t *li12 = g->klist.head; li12; li12 = li12->next) {
				g_x = LIST_ITEM(li12, K);

				if (g_x->in_processing_state)
				{
					continue;
				}

				if (g_x->o == 1 && doc_no_special_compare(&k->n, &g_x->d) == 0) {
					if (g_x->m == k->m && (k->m != 2 || !k->a_flag)) {
						doc_no_copy(&g_x->g, &k->g);
						int64_t tB = K_calc_total_sum(g_x);
						int64_t sB = 0;
						if (tB + tB1 <= tB2) {
							sB = tB;
							*sB1 = tB1;
							*sB2 = tB + tB1;

							if (k->m == 1)
							{
								set_k_s_mv('B', true, k, k1, g_x);
							}
							else if (k->m == 2 && k->y == NULL && g_x->y == NULL)
							{
								set_k_s_mv('B', true, k, k1, g_x);
							}
							else if (k->m == 2
									 && k->y != NULL
									 && k->y->op == '-'
									 && k->y->repayment == '1'
									 && g_x->y != NULL
									 && (g_x->y->op == '+' || g_x->y->op == '*')
									 && g_x->y->repayment == 0)
							{
								set_k_s_mv('B', true, k, k1, g_x);
							}
							else
							{
								set_k_s_mv('I', false, k, k1, g_x);
							}

							set_k_i(k, k1, g_x);
							set_k_g(&k->r, k, k1, g_x);
						} else {
							if (k->m == 1)
							{
								set_k_s_mv('A', true, k, k1, g_x);
							}
							else if (k->m == 2)
							{
								if (k->y != NULL
									&& g_x->y != NULL
									&& bank_info_compare(k->y, g_x->y))
								{
									if (g_x->y->op == '+' && g_x->y->repayment == 0)
									{
										set_k_s_mv('D', false, k, k1, g_x);
									}
									else if (g_x->y->op == '*' && g_x->y->repayment == 0)
									{
										set_k_s_mv('E', false, k, k1, g_x);
									}
									else
									{
										set_k_s_mv('I', false, k, k1, g_x);
									}
								}
								else if (k->y == NULL ||
										 (k->y != NULL && !(k->y->op == '+' && k->y->repayment == '1')))
								{
									set_k_s_mv('I', false, k, k1, g_x);
								}
								else if (g_x->y == NULL ||
										 (g_x->y != NULL && !((g_x->y->op == '+' || g_x->y->op == '*') && g_x->y->repayment == 0)))
								{
									set_k_s_mv('I', false, k, k1, g_x);
								}
								else if (k->y != NULL && k->y->op == '+' && k->y->repayment == '1' && g_x->y != NULL)
								{
									if (g_x->y->op == '+' && g_x->y->repayment == 0)
									{
										set_k_s_mv('D', false, k, k1, g_x);
									}
									else if (g_x->y->op == '*' && g_x->y->repayment == 0)
									{
										set_k_s_mv('E', false, k, k1, g_x);
									}
									else
									{
										set_k_s_mv('I', false, k, k1, g_x);
									}
								}
							}

							set_k_g(&g_x->d, k, k1, g_x);
							set_k_i(g_x, k, k1);

							*sB2 = tB2;
							if (tB <= tB1 && tB1 <= tB2) {
								sB = tB;
								*sB1 = tB2 - tB;
							} else if (tB <= tB2 && tB2 <= tB1) {
								sB = tB;
								*sB1 = tB2 - tB;
							} else if (tB2 <= tB && tB <= tB1) {
								sB = tB2;
								*sB1 = 0;
							} else if (tB1 <= tB && tB <= tB2) {
								sB = tB2 - tB1;
								*sB1 = tB1;
							} else if (tB1 <= tB2 && tB2 <= tB) {
								sB = tB2 - tB1;
								*sB1 = tB1;
							} else if (tB2 <= tB1 && tB1 <= tB) {
								sB = 0;
								*sB1 = tB2;
							}
						}
						g_x->a = sB;
					}
					printf("CLEAR GX_U g_x->d: %s\n", g_x->d.s);
					doc_no_clear(&g_x->u);
				}
			}
		}
	}
	return 0;
}

int AD_processO(K *k) {
	K *k1, *k2;
	int64_t tB1 = 0;
	int64_t tB2 = 0;
	int64_t sB, sB1, sB2;
	bool has_d = false;

	printf("process new K. K->o = %d\n", k->o);

	K_preprocess_L(k);
	K_set_pos_data(k);

	switch (k->o) {
	case 1:
		doc_no_copy(&k->i1, &k->d);
		if (doc_no_is_not_empty(&k->r)) {
			doc_no_copy(&k->u, &k->r);
			doc_no_copy(&k->b, &k->d);
		}
		else
		{
			doc_no_copy(&k->b, &k->d);
		}

		if (k->m == 1)
		{
			set_k_s_mv('A', true, k, NULL, NULL);
		}
		else if (k->m == 2)
		{
			if (k->y == NULL)
			{
				if (!doc_no_is_empty(&k->r))
				{
					printf("переоформление с выплатой");
				}
				set_k_s('I', k, NULL, NULL);
			}
			else
			{
				if (check_k_y(k, '+', 0))
				{
					set_k_s('D', k, NULL, NULL);
				}
				else if (check_k_y(k, '*', 0))
				{
					set_k_s('E', k, NULL, NULL);
				}
                else if (check_k_y(k, '+', '0') || check_k_y(k, '+', '1'))
                {
                    /* C#: paymentType != Refund && reissue:
                     *   prev_blank_nr == ""  CancelRefundNonCashItems ('G')
                     *   иначе         ошибка  OtherItems ('H') */
                    if (k->y->prev_blank_nr[0] == 0)
                        set_k_s('G', k, NULL, NULL);
                    else
                        set_k_s('H', k, NULL, NULL);
                }
                else
                {
                    /* Продажа, но y не соответствует Payment/FastPayment
                     * (op='-' и любой repayment, или op='+' с repayment!=0/'0'/'1').
                     * По C#  OtherItems. Не оставляем s=0 (UB). */
                    printf("K->d=%s: Y не соответствует продаже "
                           "(op='%c', repayment=0x%02x)\n",
                           k->d.s ? k->d.s : "",
                           k->y->op, (uint8_t)k->y->repayment);
                    set_k_s('H', k, NULL, NULL);
                }
			}
		}

		AD_makeCheque(k, &k->d, 1, _ad->t1055, 0);
		break;
	case 2:
		if (doc_no_is_not_empty(&k->d))
		{
			doc_no_copy(&k->i2, &k->d);
		}

		doc_no_copy(&k->i21, &k->r);

		k1 = K_divide(k, 1, &tB1);
		
		if (doc_no_is_not_empty(&k1->d))
		{
			doc_no_copy(&k1->b, &k1->d);
		}
		else
		{
			doc_no_copy(&k1->d, &k1->r);
			doc_no_copy(&k1->b, &k1->r);
		}

		doc_no_copy(&k->b, &k->r);

		tB2 = K_calc_total_sum(k);
		if (tB1 > tB2)
		{
			sB1 = sB2 = tB2;
			doc_no_copy(&k->g, &k1->d);
			doc_no_copy(&k1->g, &k1->d);
			set_k_i(k1, k, NULL);
		}
		else
		{
			sB1 = sB2 = tB1;
			doc_no_copy(&k->g, &k->r);
			doc_no_copy(&k1->g, &k1->r);
			set_k_i(k, k1, NULL);
		}

		if (k->m == 1)
		{
			if (tB1 > tB2)
			{
				set_k_s_mv('A', true, k, k1, NULL);
			}
			else
			{
				set_k_s_mv('B', true, k, k1, NULL);
			}
		}
		else if (k->m == 2)
		{
			if (k->y == NULL)
			{
				if (tB1 <= tB2)
				{
					set_k_s_mv('B', true, k, k1, NULL);
				}
				else
				{
					set_k_s('I', k, k1, NULL);
				}
			}
			else
			{
				if (tB1 > tB2)
				{
					if (check_k_y(k, '+', 0))
					{
						set_k_s('D', k, k1, NULL);
					}
					else if (check_k_y(k, '*', 0))
					{
						set_k_s('E', k, k1, NULL);
					}
					else
					{
    					set_k_s('I', k, k1, NULL);
					}
				}
				else if (tB1 < tB2)
				{
					if (check_k_y(k, '-', '0'))
					{
						set_k_s('F', k, k1, NULL);
					}
					else
					{
						set_k_s('I', k, k1, NULL);
					}
				}
				else
				{
					// TODO Потенциальная ошибка (tB1 == tB2)
					printf("ошибка: tB1 == tB2");
					set_k_s('I', k, k1, NULL);
				}
			}
		}

		if (doc_no_is_not_empty(&k->n)) {
			tB2 = K_calc_total_sum(k);
			AD_makeReissue(k, k1, _ad->t1055, tB1, tB2, &sB1, &sB2);
		}

		AD_makeCheque(k, &k->r, 2, _ad->t1055, sB2);
		if (k1 != NULL && k1->llist.count > 0)
		{
			AD_makeCheque(k1, &k1->d, 1, _ad->t1055, sB1);
		}
		break;
	case 3:
		doc_no_copy(&k->b, &k->r);
		doc_no_copy(&k->i1, &k->r);
		AD_makeAnnul(k, 1, 1, _ad->t1055);
		break;
	case 4:
		has_d = doc_no_is_not_empty(&k->d);

		if (has_d)
		{
			doc_no_copy(&k->i2, &k->r);
			doc_no_copy(&k->i21, &k->d);
		}
		else
		{
			doc_no_copy(&k->i2, &k->r);
			doc_no_copy(&k->i21, &k->r);
		}

		tB2 = 0;
		k2 = K_divide(k, 2, &tB2);
		tB1 = K_calc_total_sum_by_P(k, 1);

		if (has_d)
		{
			doc_no_copy(&k->b, &k->d);
		}
		else
		{
			doc_no_copy(&k->d, &k->r);
			doc_no_copy(&k->b, &k->r);
		}

		doc_no_copy(&k2->b, &k->r);

		if (tB1 > tB2)
		{
			sB = tB2;
			doc_no_copy(&k->g, &k->d);
			doc_no_copy(&k2->g, &k->d);
			set_k_i(k, k2, NULL);
		}
		else
		{
			sB = tB1;
			doc_no_copy(&k->g, &k->r);
			doc_no_copy(&k2->g, &k->r);
			set_k_i(k2, k, NULL);
		}

		AD_makeAnnulReturn(k, k2, _ad->t1055, sB, tB1, tB2, has_d);
		break;
	}
	return 0;
}

int AD_process(K* k) {
    if (k_dt == 0)
    {
        k_dt = time(NULL);
    }
    k->dt = k_dt;
    
    AD_processO(k);
    AD_save();    
	AD_calc_sum();
    
#ifdef TEST_PRINT
static int stage = 0;
	AD_calc_sum();
	char buf[1024];
	sprintf(buf, "stage%d.txt", ++stage);
	FILE *f = fopen(buf, "w");
	AD_print(f);
	fclose(f);
#endif
    return 0;
}

#define REQUIRED_K_MASK (0x71 + 0x400 + 0x800)
#define REQUIRED_L_MASK 0x1F
#define ERR_INVALID_VALUE   E_KKT_ILL_ATTR
#define ERR_NO_REQ_ATTR   	E_KKT_NO_ATTR

static K* _k = NULL;
static L* _l = NULL;
static P1* _p1 = NULL;
static uint32_t _kMask;
static uint32_t _lMask;
static uint32_t _p1Mask;

static int process_string_value(const char *tag, const char *name, const char *val,
	size_t max_size,
	uint32_t *mask,
	uint32_t mask_value,
	char **out) {
	size_t len = val != 0 ? strlen(val) : 0;
	if (len == 0) {
		printf("%s/@%s: Пустое значение\n", tag, name);
		return ERR_INVALID_VALUE;
	} else if (len > max_size) {
		printf("%s/@%s: Превышение длины\n", tag, name);
		return ERR_INVALID_VALUE;
	}
	*out = strdup(val);
	*mask |= mask_value;

	return 0;
}

static int process_string_value_allow_empty(const char *tag, const char *name,
                                            const char *val, size_t max_size,
                                            uint32_t *mask, uint32_t mask_value,
                                            char **out) {
    size_t len = val != 0 ? strlen(val) : 0;
    if (len > max_size) {
        printf("%s/@%s: Превышение длины\n", tag, name);
        return ERR_INVALID_VALUE;
    }
    *out = val ? strdup(val) : NULL;   /* пустая строка = strdup("") */
    *mask |= mask_value;
    return 0;
}

static int process_int_value(const char *tag, const char *name, const char *val,
	int64_t min, int64_t max,
	uint32_t *mask,
	uint32_t mask_value,
	int64_t *out) {
	char *endp;
	int64_t v = strtoll(val, &endp, 10);

	if (endp == NULL || *endp != 0) {
		printf("%s/@%s: Ошибка преобразования к целому типу\n", tag, name);
		return ERR_INVALID_VALUE;
	}

	if (v < min || v > max) {
		printf("%s/@%s: Недопустимое значение\n", tag, name);
		return ERR_INVALID_VALUE;
	}

	*out = v;
	*mask |= mask_value;

	return 0;
}

static int process_doc_no_value(const char *tag, const char *name, const char *val,
	uint32_t *mask,
	uint32_t mask_value,
	bool can_stars,
	doc_no_t *out) {
	const char *s = val;
	int i;

//	printf("%s/@%s: %s\n", tag, name, val);
	for (i = 0; *s && i < 14; i++, s++) {
		if (!isdigit(*s) && (!can_stars || *s != '*' || i == 0 || i >= 4)) {
			printf("%s/@%s: Неправильный символ в номере документа\n", tag, name);
			return ERR_INVALID_VALUE;
		}
	}

//	printf("  i = %d\n", i);
	if (i != 13 && i != 14) {
		printf("%s/@%s: Неправильная длина номера документа\n", tag, name);
		return ERR_INVALID_VALUE;
	}

	doc_no_init(out, val);
	*mask |= mask_value;

	return 0;
}

static int process_currency_value(const char *tag, const char *name,
	const char *val,
	uint32_t *mask,
	uint32_t mask_value,
	int64_t *out)
{
	char *endp;
	double v = strtod(val, &endp);

	if (endp == NULL || *endp != 0) {
		printf("%s/@%s: Ошибка преобразования к вещественному типу\n", tag, name);
		return ERR_INVALID_VALUE;
	}

	*out = (int64_t)((v + 0.009) * 100);
	*mask |= mask_value;

	return 0;
}

static int process_phone_value(const char *tag, const char *name,
	const char *val,
	uint32_t *mask,
	uint32_t mask_value,
	char **out)
{
	char *s;
	if (val == NULL || val[0] == 0) {
		printf("%s/@%s: неправильная длина", tag, name);
		return ERR_INVALID_VALUE;
	}
	size_t len = strlen(val);
	char f = val[0];
	if ((f == '+' && len > 15) || (f == '8' && len > 11)) {
		printf("%s/@%s: неправильная длина", tag, name);
		return ERR_INVALID_VALUE;
	}

	if (f == '8') {
		s = (char *)malloc(len + 2);
		s[0] = '+';
		s[1] = '7';
		memcpy(s + 2, val + 1, len - 1);
		s[len + 1] = 0;
	} else
		s = strdup(val);
	*out = s;
	*mask |= mask_value;

	return 0;
}

static int process_email_value(const char *tag, const char *name,
	const char *val,
	uint32_t *mask,
	uint32_t mask_value,
	char **out)
{
	int len = strlen(val);
	if (len < 3 || len > 64) {
		printf("%s/@%s: неправильная длина", tag, name);
		return ERR_INVALID_VALUE;
	}

	int at = -1;
	for (int i = 0; i < len; i++) {
		if (val[i] == '@') {
			if (i == 0 || at >= 0) {
				printf("%s/@%s: Неправильное значение", tag, name);
				return ERR_INVALID_VALUE;
			}
    		at = i;
		}
	}
	if (at == -1 || at == len - 1) {
		printf("%s/@%s: Неправильное значение", tag, name);
		return ERR_INVALID_VALUE;
    }
    

	*out = strdup(val);
	*mask |= mask_value;

	return 0;
}

int check_str_len(const char *tag, const char *name, const char *val,
	size_t len1, size_t len2)
{
	size_t len = strlen(val);
	if (len != len1 && len != len2) {
		printf("%s/@%s: неправильная длина\n", tag, name);
		return ERR_INVALID_VALUE;
	}
	return 0;
}

// обработка XML
int kkt_xml_callback(bool check, int evt, const char *name, const char *val)
{
	int64_t v64;
	int ret;

	switch (evt) {
	case 0:
	    if (_k) {
	        K_destroy(_k);
	        _k = NULL;
	    }
	    if (_l) {
	        L_destroy(_l);
	        _l = NULL;
	    }
	    if (_p1) {
	        P1_destroy(_p1);
	        _p1 = NULL;
	    }
	    
	    
	    if (!check)
	    {
	        k_dt = time(NULL);
	    }
	    
		break;
	case 1:
		if (strcmp(name, "K") == 0) {
			if (_l != NULL) {
				L_destroy(_l);
				_l = NULL;
			}
			if (_k != NULL)
				K_destroy(_k);
			_k = K_create();
			_kMask = 0;
		} else if (strcmp(name, "L") == 0) {
			if (_l != NULL)
				L_destroy(_l);
			_l = L_create();
			_lMask = 0;
		} else if (strcmp(name, "P1") == 0) {
			if (_p1 != NULL)
				P1_destroy(_p1);
			_p1 = P1_create();
			_p1Mask = 0;
		}
		break;
	case 2:
		if (strcmp(name, "K") == 0) {
			if (!check) {
				AD_process(_k);
			} else {
				const char tags[] = "ODRNPHMTEAZV";
				for (int i = 0, mask = 1; i < ASIZE(tags); i++, mask <<= 1) {
					bool required = (REQUIRED_K_MASK & mask) != 0;
					bool present = (_kMask & mask) != 0;

					if (i == 1)
						required = _k->o <= 2;

					if (required && !present) {
						printf("Обязательный атрибут K/@%c отсутствует\n",
							tags[i]);
						return ERR_NO_REQ_ATTR;
					}
				}
				K_destroy(_k);
			}
			_k = NULL;
		} else if (strcmp(name, "L") == 0) {
			if (!check) {
				K_addL(_k, _l);
			} else {
				const char tags[] = "SPRTNC";
				for (int i = 0, mask = 1; i < ASIZE(tags); i++, mask <<= 1) {
					bool required = (REQUIRED_L_MASK & mask) != 0;
					bool present = (_lMask & mask) != 0;

					if (i == 5 && _l->n > 0 && _l->n <= 4)
						required = true;

					if (required && !present) {
						printf("Обязательный атрибут L/@%c отсутствует\n",
							tags[i]);
						return ERR_NO_REQ_ATTR;
					}
				}
				L_destroy(_l);
			}
			_l = NULL;
		} else if (strcmp(name, "P1") == 0) {
			if (!check) {
				AD_setP1(_p1);
				if (_p1->c)
					cashier_set_name(_p1->c);
			} else
				P1_destroy(_p1);
			_p1 = NULL;
		}
		break;
	case 3:
		if (_l != NULL) {
			if (strcmp(name, "S") == 0) {
				if ((ret = process_string_value("L", name, val, 128, &_lMask, 0x1,
					&_l->s)) != 0)
					return ret;
			} else if (strcmp(name, "P") == 0) {
				if ((ret = process_int_value("L", name, val, 1, 4,
					&_lMask, 0x02, &v64)) != 0)
					return ret;
				_l->p = (uint8_t)v64;
			} else if (strcmp(name, "R") == 0) {
				if ((ret = process_int_value("L", name, val, 1, 4,
					&_lMask, 0x04, &v64)) != 0)
					return ret;
				_l->r = (uint8_t)v64;
			} else if (strcmp(name, "T") == 0) {
				if ((ret = process_currency_value("L", name, val,
					&_lMask, 0x08, &_l->t)) != 0)
					return ret;
			} else if (strcmp(name, "N") == 0) {
				if ((ret = process_int_value("L", name, val, 0, 12,
					&_lMask, 0x10, &v64)) != 0)
					return ret;
				_l->n = (uint8_t)v64;
			} else if (strcmp(name, "C") == 0) {
				if ((ret = process_currency_value("L", name, val,
					&_lMask, 0x20, &_l->c)) != 0)
					return ret;
			} else if (strcmp(name, "I") == 0) {
				if ((ret = check_str_len("L", name, val, 10, 12)) != 0 ||
					(ret = process_int_value("L", name, val, 0, INT64_MAX,
						&_lMask, 0x40, &v64)) != 0)
					return ret;
				_l->i = v64;
			} else if (strcmp(name, "H") == 0) {
				if ((ret = process_phone_value("L", name, val, &_lMask, 0x80,
					&_l->h)) != 0)
					return ret;
			} else if (strcmp(name, "Z") == 0) {
				if ((ret = process_string_value_allow_empty("L", name, val, 255, &_lMask, 0x100,
					&_l->z)) != 0)
					return ret;
			}
		} else if (_k != NULL) {
			if (strcmp(name, "O") == 0) {
				if ((ret = process_int_value("K", name, val, 0, 4,
					&_kMask, 0x1, &v64)) != 0)
					return ret;
				_k->o = (uint8_t)v64;
			} else if (strcmp(name, "D") == 0) {
				if ((ret = process_doc_no_value("K", name, val, &_kMask, 0x2, false, &_k->d)) != 0)
					return ret;
			} else if (strcmp(name, "R") == 0) {
				if ((ret = process_doc_no_value("K", name, val, &_kMask, 0x4, true, &_k->r)) != 0)
					return ret;
			} else if (strcmp(name, "N") == 0) {
				if ((ret = process_doc_no_value("K", name, val, &_kMask, 0x8, true, &_k->n)) != 0)
					return ret;
			} else if (strcmp(name, "P") == 0) {
				if ((ret = check_str_len("K", name, val, 10, 12)) != 0 ||
					(ret = process_int_value("K", name, val, 0, INT64_MAX,
						&_kMask, 0x10, &v64)) != 0)
					return ret;
				_k->p = v64;
			} else if (strcmp(name, "H") == 0) {
				if ((ret = process_phone_value("K", name, val,
					&_kMask, 0x20, &_k->h)) != 0)
					return ret;
			} else if (strcmp(name, "M") == 0) {
				if ((ret = process_int_value("K", name, val, 0, 3,
					&_kMask, 0x40, &v64)) != 0)
					return ret;
				_k->m = (uint8_t)v64;
			} else if (strcmp(name, "T") == 0) {
				if ((ret = process_phone_value("K", name, val,
					&_kMask, 0x80, &_k->t)) != 0)
					return ret;
			}  else if (strcmp(name, "E") == 0) {
				if ((ret = process_email_value("K", name, val,
					&_kMask, 0x100, &_k->e)) != 0)
					return ret;
			}  else if (strcmp(name, "A") == 0) {
				_k->a_flag = true;
				_kMask |= 0x200;
				return 0;
			} else if (strcmp(name, "Z") == 0) {
				if ((ret = process_string_value_allow_empty("K", name, val, 255, &_kMask, 0x400,
					&_k->z)) != 0)
					return ret;
			} else if (strcmp(name, "V") == 0) {
				if ((ret = process_int_value("V", name, val, 0, 2,
					&_kMask, 0x800, &v64)) != 0)
					return ret;
				_k->v = (uint8_t)v64;
			} else {
				printf("Unknown tag %s=\"%s\"\n", name, val);
			}
		} else if (_p1 != NULL) {
			if (strcmp(name, "I") == 0) {
				_p1->i = strdup(val);
				_p1Mask |= 0x01;
			} else if (strcmp(name, "P") == 0) {
				_p1->p = strdup(val);
				_p1Mask |= 0x02;
			} else if (strcmp(name, "T") == 0) {
				_p1->t = strdup(val);
				_p1Mask |= 0x04;
			} else if (strcmp(name, "C") == 0) {
				_p1->c = strdup(val);
				_p1Mask |= 0x08;
			}
		}
		break;
	case 4:
		break;
	}
	return 0;
}

static void AD_sum_add(S *dst, S *src) {
	dst->n += src->n;
	dst->e += src->e;
	dst->p += src->p;
	dst->b += src->b;
	dst->a += src->a;
}


void C_calc_sum(C *c) {
	memset(&c->sum, 0, sizeof(c->sum));
	for (list_item_t *li2 = c->klist.head; li2 != NULL; li2 = li2->next) {
		K *k = LIST_ITEM(li2, K);
		int64_t d = doc_no_to_i64(&k->d);
		int64_array_add(&_ad->docs, d, true);

		if (k->llist.count == 0)
			continue;

		struct S ks = { 0, 0, 0, 0, 0 };
		K_calc_sum(k, &ks);

		if (k->a > 0) {
			ks.b = k->a;
			switch (k->m) {
			case 1:
				ks.n -= k->a;
				break;
			case 2:
				ks.e -= k->a;
				break;
			case 3:
				ks.p -= k->a;
				break;
			}
		}

		AD_sum_add(&c->sum, &ks);
	}
}


void K_list_calc_sum(list_t *klist, S *sum) {
	memset(sum, 0, sizeof(S));
	for (list_item_t *li2 = klist->head; li2 != NULL; li2 = li2->next) {
		K *k = LIST_ITEM(li2, K);
		int64_t d = doc_no_to_i64(&k->d);
		int64_array_add(&_ad->docs, d, true);

		if (k->llist.count == 0)
			continue;

		struct S ks = { 0, 0, 0, 0, 0 };
		K_calc_sum(k, &ks);

		if (k->a > 0) {
			ks.b = k->a;
			switch (k->m) {
			case 1:
				ks.n -= k->a;
				break;
			case 2:
				ks.e -= k->a;
				break;
			case 3:
				ks.p -= k->a;
				break;
			}
		}

		AD_sum_add(sum, &ks);
	}
}


void AD_calc_sum() {
	memset(_ad->sum, 0, sizeof(_ad->sum));
	_ad->docs.count = 0;

	for (list_item_t *li1 = _ad->clist.head; li1 != NULL; li1 = li1->next) {
		C *c = LIST_ITEM(li1, C);
		memset(&c->sum, 0, sizeof(c->sum));
		for (list_item_t *li2 = c->klist.head; li2 != NULL; li2 = li2->next) {
			K *k = LIST_ITEM(li2, K);
			int64_t d = doc_no_to_i64(&k->d);
			int64_array_add(&_ad->docs, d, true);

			if (k->llist.count == 0 || doc_no_is_not_empty(&k->u))
				continue;

			struct S ks = { 0, 0, 0, 0, 0 };
			S *s = &_ad->sum[c->t1054 - 1];

			K_calc_sum(k, &ks);

			if (k->a > 0) {
				ks.b = k->a;
				switch (k->m) {
				case 1:
					ks.n -= k->a;
					break;
				case 2:
					ks.e -= k->a;
					break;
				case 3:
					ks.p -= k->a;
					break;
				}
			}

			AD_sum_add(&c->sum, &ks);
			AD_sum_add(s, &ks);
		}
	}
}

bool AD_get_state(AD_state *s) {
	memset(s, 0, sizeof(*s));

	for (list_item_t *li1 = _ad->clist.head; li1 != NULL; li1 = li1->next) {
		C *c = LIST_ITEM(li1, C);
		size_t n = 0;
		uint32_t order_id = 0;
		int64_t cashless_sum = 0;
		int64_t cash_sum = 0;

		for (list_item_t *li2 = c->klist.head; li2 != NULL; li2 = li2->next) {
			K *k = LIST_ITEM(li2, K);
			if (doc_no_is_empty(&k->u)) {
				n++;
				if (k->m == 2) {
					int64_t sum = K_calc_total_sum(k);
					sum -= k->a;

					cashless_sum +=	(c->t1054 == 1 || c->t1054 == 4)
						? sum
						: -sum;
				} else if (k->m == 1) {
					int64_t sum = K_calc_total_sum(k);
					sum -= k->a;

					cash_sum +=	(c->t1054 == 1 || c->t1054 == 4)
						? sum
						: -sum;
				}

				if (k->y != NULL && k->y->req_id > order_id)
				{
					order_id = k->y->req_id;
                }
			}
		}
		
		if (n > 0)
			s->actual_cheque_count++;

		if (cashless_sum != 0)
		{
			s->cashless_total_sum += cashless_sum;
			s->cashless_cheque_count++;
			s->order_id = order_id;
		}
		
		if (cash_sum != 0)
		{
		    s->cash_total_sum += cash_sum;
		}
	}

	return s->actual_cheque_count > 0;
}

// получение документов для переоформления
size_t AD_get_reissue_docs(int64_array_t* docs) {
	int64_array_clear(docs);
	for (list_item_t *li1 = _ad->clist.head; li1 != NULL; li1 = li1->next) {
		C *c = LIST_ITEM(li1, C);
		for (list_item_t *li2 = c->klist.head; li2 != NULL; li2 = li2->next) {
			K *k = LIST_ITEM(li2, K);
			if (!doc_no_is_empty(&k->u)) {
				int64_t d = doc_no_to_i64(&k->d);
				int64_array_add(docs, d, true);
			}
		}
	}
	return docs->count;
}

#ifdef TEST_PRINT

#define CN(s) ((s) ? (s) : "")

void bank_info_print(FILE *fd, struct bank_info *b)
{
	fprintf(fd, "%.7lu;%s;%c;%s;",
		b->req_id,
		b->term_id,
		b->op,
		b->ticket ? "П" : "У");

	if (b->repayment == 0)
	{
		fprintf(fd, ";");
	}
	else if (b->repayment == '0')
	{
		fprintf(fd, "0;");
	}
	else
	{
		fprintf(fd, "1(%s);", b->prev_blank_nr);
	}

	fprintf(fd, "%s/%lu.%lu", b->blank_nr, b->amount/100, b->amount % 100);
}

void AD_print(FILE *fd) {
	fprintf(fd, "AD\n");
	S *s = _ad->sum;
	const char *s_title[] = { "Приход", "Возврат прихода", "Расход", "Возврат расхода" };
	for(size_t i = 0; i < 4; i++, s++) {
		fprintf(fd, "  SUM[%s]\n", s_title[i]);
		fprintf(fd, "    N = %ld\n", s->n);
		fprintf(fd, "    E = %ld\n", s->e);
		fprintf(fd, "    P = %ld\n", s->p);
		fprintf(fd, "    B = %ld\n", s->b);
		fprintf(fd, "    A = %ld\n", s->a);
	}

	for (list_item_t *li1 = _ad->clist.head; li1; li1 = li1->next) {
		C *c = LIST_ITEM(li1, C);
		fprintf(fd, "C (P=%lu, H=%s, T1054=%d, T1055=%d, PE=%s)\n", c->p, c->h, c->t1054, c->t1055, CN(c->pe));
		fprintf(fd, "  SUM\n");
		fprintf(fd, "    N = %ld\n", c->sum.n);
		fprintf(fd, "    E = %ld\n", c->sum.e);
		fprintf(fd, "    P = %ld\n", c->sum.p);
		fprintf(fd, "    B = %ld\n", c->sum.b);
		fprintf(fd, "    A = %ld\n", c->sum.a);
		for (list_item_t *li2 = c->klist.head; li2; li2 = li2->next) {
			K *k = LIST_ITEM(li2, K);
			fprintf(fd, "  K (P=%ld, H=%s, M=%d, ", k->p, k->h, k->m);
			fprintf(fd, "D=%s, R=%s, \n     N=%s, ", CN(k->d.s), CN(k->r.s), CN(k->n.s));
			fprintf(fd, "I1=%s, I2=%s, I21=%s, ", CN(k->i1.s), CN(k->i2.s), CN(k->i21.s)); 
			fprintf(fd, "U=%s, A=%ld,\n     ", CN(k->u.s), k->a);
			fprintf(fd, "B=%s, ", CN(k->b.s));
			fprintf(fd, "T=%s, E=%s\n     ", CN(k->t), CN(k->e));
			fprintf(fd, "S=%c\n     ", k->s);
			fprintf(fd, "print_state=%d\n     ", k->print_state);
			fprintf(fd, "bank_state=%d\n     ", k->bank_state);
			fprintf(fd, "Y=");
			if (k->y)
			{
				bank_info_print(fd, k->y);
			}
			fprintf(fd, ")\n");
			for (list_item_t *li3 = k->llist.head; li3; li3 = li3->next) {
				L *l = LIST_ITEM(li3, L);
				fprintf(fd, "       L (S=%s, P=%d, R=%d, ", l->s, l->p, l->r);
				fprintf(fd, "T=%ld, N=%d, C=%ld)\n", l->t, l->n, l->c);
			}
		}
	}
}

void K_print(FILE *fd, K *k, int indent)
{
	fprintf(fd, "%*s (P=%ld, H=%s, M=%d, ", indent + 1, "K", k->p, k->h, k->m);
	fprintf(fd, "D=%s, R=%s, N=%s, ", CN(k->d.s), CN(k->r.s), CN(k->n.s));
	fprintf(fd, "I1=%s, I2=%s, I21=%s, ", CN(k->i1.s), CN(k->i2.s), CN(k->i21.s));
	fprintf(fd, "U=%s, A=%ld,", CN(k->u.s), k->a);
	fprintf(fd, "B=%s, ", CN(k->b.s));
	fprintf(fd, "T=%s, E=%s, ", CN(k->t), CN(k->e));
	fprintf(fd, "S=%c, ", k->s);
	fprintf(fd, "Y=");
	if (k->y)
	{
		bank_info_print(fd, k->y);
	}
	fprintf(fd, ")\n");
	for (list_item_t *li3 = k->llist.head; li3; li3 = li3->next) {
		L *l = LIST_ITEM(li3, L);
		fprintf(fd, "%*s (S=%s, P=%d, R=%d, T=%ld, N=%d, C=%ld)\n", indent + 3, "L", l->s, l->p, l->r, l->t, l->n, l->c);
	}
}

const char * get_cart_description(SubCart *sc)
{
	switch (sc->type)
	{
		case 'A':
			return "A-НАЛ";
		case 'B':
			return "B-ВОЗВР НАЛ";
		case 'C':
			return "C-ОТМ БЕЗНАЛ";
		case 'D':
			return "D-БЕЗНАЛ";
		case 'E':
			return "E-СБП";
		case 'F':
			return "F-ВОЗВР БЕЗНАЛ";
		case 'G':
			return "G-ОТМ ВОЗВР ПО КАРТЕ";
		case 'H':
			return "H-ДРУГИЕ";
		default:
			return "I-ОШИБКА";
	}
}

void cart_print(FILE *fd)
{
	fprintf(fd, "------------------SC BEGIN------------------\n");
	for (int i = 0; i < MAX_SUB_CART; i++)
	{
		SubCart *sc = &cart.sc[i];
		if (sc->documents.count > 0)
		{
			fprintf(fd, "[%s]\n", get_cart_description(sc));

			for (list_item_t* li1 = sc->documents.head; li1; li1 = li1->next)
			{
				D *d = LIST_ITEM(li1, D);
				for (list_item_t* li2 = d->related.head; li2; li2 = li2->next)
				{
					K *k = LIST_ITEM(li2, K);
					K_print(fd, k, k->i ? 2 : 4);
				}
			}
		}
	}
	fprintf(fd, "------------------SC END------------------\n");
}

#endif

Cart cart;

void sub_cart_init(SubCart *sc, char type)
{
	sc->type = type;
	sc->c = NULL;
	sc->documents.delete_func = (list_item_delete_func_t)D_destroy;
}

void sub_cart_clear(SubCart *sc)
{
	list_clear(&sc->documents);
	sc->c = NULL;
}

void cart_init()
{
	for (int i = 0; i < MAX_SUB_CART; i++)
	{
		sub_cart_init(&cart.sc[i], (char)('A' + i));
	}
	cart.ordered_count = 0;
}

void cart_clear()
{
	for (int i = 0; i < MAX_SUB_CART; i++)
	{
		sub_cart_clear(&cart.sc[i]);
	}
	cart.ordered_count = 0;
}

D *find_d_for_g(SubCart *sc, K* k)
{
	for (list_item_t* li1 = sc->documents.head; li1; li1 = li1->next)
	{
		D* d = LIST_ITEM(li1, D);
		K* k1 = LIST_ITEM(d->related.head, K);

		if (doc_no_compare(&k->g, &k1->g) == 0)
		{
			return d;
		}
	}

	return NULL;
}

D *add_k_to_sub_cart(C* c, K* k)
{
    char subcart = k->s;

    /*
     * Страховка: если s не задана (баг в AD_processO или новый путь
     * создания K), не лезем в cart.sc[-65] через SUB_CART_INDEX(0).
     * Кладём в 'H' (OtherItems)  то же, что делает C# по умолчанию.
     */
    if (subcart < 'A' || subcart > 'I') {
        printf("add_k_to_sub_cart: k=%p d=%s, s=0x%02x не задан "
               " кладём в 'H'\n",
               (void *)k, k->d.s ? k->d.s : "",
               (unsigned char)subcart);
        subcart = 'H';
        k->s     = 'H';
    }

//	if (k->s == 0)
//	{
//		printf("ОШИБКА: у k не установлена подкорзина!!!!!!\n");
//	}

	int index = SUB_CART_INDEX(k->s);
	SubCart *sc = &cart.sc[index];
	D* d;
	
	// инифиализируем чек для корзины
	if (sc->c == NULL)
	{
	    sc->c = c;
	}

	// если нет g, то сразу добавляем в подкорзину
	if (doc_no_is_empty(&k->g))
	{
		d = D_create();
		d->k = k;
		list_add(&d->related, k);
		list_add(&sc->documents, d);
	}
	else // если g есть, то тут возможны варианты - первым попался подчинённый документ или основной
	{
		d = find_d_for_g(sc, k);
		if (d == NULL)
		{
			d = D_create();
			if (k->i)
			{
				d->k = k;
			}

			list_add(&d->related, k);
			list_add(&sc->documents, d);
		}
		else
		{
			if (k->i)
			{
				d->k = k;
				list_add_head(&d->related, k);
			}
			else
			{
				list_add(&d->related, k);
			}
		}
	}

	return d;
}

typedef bool (*doc_func_t)(void *obj, SubCart *sc, D *d);

D* cart_get_first_document(void *obj, doc_func_t predicate)
{
	for (int i = 0; i < MAX_SUB_CART; i++)
	{
		SubCart *sc = &cart.sc[i];
		if (sc->documents.count > 0)
		{
		    for (list_item_t* li = sc->documents.head; li != NULL; li = li->next)
		    {
		        D* v = LIST_ITEM(li, D);
		        
		        if (predicate(obj, sc, v))
		        {
		            return v;
		        }
		    }
        }
    }    
    
    return NULL;
}

int64_t D_total_sum(D *d)
{
    int64_t s = d->k->a /* - A0 */;   // A0 в C нет; в C# K.A0 = k.A встречного предоставления
    if (!d->related.head || d->related.count == 0)
        return K_calc_total_sum(d->k) - d->k->a;
    s = 0;
    L *first_l = LIST_ITEM(d->k->llist.head, L);
    for (list_item_t *li = d->related.head; li; li = li->next) {
        K *k = LIST_ITEM(li, K);
        int64_t v = K_calc_total_sum(k) - k->a;
        L *l0 = LIST_ITEM(k->llist.head, L);
        if (first_l && l0 && first_l->p != l0->p)
            v = -v;
        s += v;
    }
    return s;
}

int D_group_count(D *d) {
    return (!d->group || d->group->count == 0) ? 1 : (int)d->group->count;
}

int D_kind(D *d) { return d->k->v; }

void cart_foreach_document(void *obj, doc_func_t action)
{
	for (int i = 0; i < MAX_SUB_CART; i++)
	{
		SubCart *sc = &cart.sc[i];
		if (sc->documents.count > 0)
		{
		    for (list_item_t* li = sc->documents.head; li != NULL; li = li->next)
		    {
		        D* v = LIST_ITEM(li, D);
		                
		        action(obj, sc, v);
		    }
        }
    }    
}

bool pair_predicate(D *item, __attribute__((unused)) SubCart *sc, D* v)
{
    if (item == NULL || item->k == NULL) {
        return false;
    }

	if (v == NULL || v->k == NULL) {
		return false;
    }
        
	if (v->k->y == NULL || item->k->y == NULL) {
		return false;
    }
		
    return v->k->y->op == '-'
        && v->k->y->repayment != '\x0'
        && str_no_special_compare(v->k->y->prev_blank_nr, item->k->y->blank_nr) == 0;
}

//typedef struct
//{
//    SubCart *sc;
//    D *d;
//} refund_arg_t;

//bool refund_action(refund_arg_t* obj, SubCart *vsc, D* v)
//{
//    if (v->group == NULL
//			&& v->k->c != 0
//			&& v->k->c == obj->d->k->c
//			&& obj->sc == vsc)
//    {
//        v->group = obj->d->group;
//        list_add_if_not_exist(obj->d->group, v);
//    }
//    
//    return true;
//}

bool other_action(D *d, __attribute__((unused)) SubCart *vsc, D *v)
{
    if (v->k->y == NULL || d->k->y == NULL)
        return true;
    if (v->group != NULL)
        return true;

    if (!(d->name && v->name && strcmp(d->name, v->name) == 0))
        return true;
    if (v->name && strcmp(v->name, "ВОЗВРАТ") == 0 && v->k->v != d->k->v)
        return true;

    /*
     * Дискриминатор одна и та же банковская операция:
     *   1) если у обоих задан bank_dt (K прошёл POS)  по нему;
     *   2) иначе, если у обоих задан req_id (express order_id)  по нему;
     *   3) иначе не группируем: без метки операции любая группировка
     *      склеит посторонние документы.
     */
    int match = 0;
    if (v->k->bank_dt && d->k->bank_dt) {
        match = (strcmp(v->k->bank_dt, d->k->bank_dt) == 0);
    } else if (v->k->y->req_id != 0 && d->k->y->req_id != 0) {
        match = (v->k->y->req_id == d->k->y->req_id);
    } else {
        return true;
    }
    if (!match)
        return true;

    v->group = d->group;
    list_add_if_not_exist(d->group, v);
    return true;
}

void cart_set_groups()
{
    /* ---------- ПРОХОД 1: пары ОСПП/ВОЗВРАТ + имена ---------- */
    for (int i = 0; i < MAX_SUB_CART; i++) {
        SubCart *val = &cart.sc[i];
        for (list_item_t *li = val->documents.head; li; li = li->next) {
            D *d = LIST_ITEM(li, D);
            if (d->k->y == NULL)
                continue;

            /* 1a. Для non-refund ищем пару-refund по prev_blank_nr */
            if (d->k->y->op != '-') {
                D *pair = cart_get_first_document(d,
                                                  (doc_func_t)pair_predicate);
                if (pair != NULL) {
                    d->name = strdup("ОСПП");
                    long long sum = d->k->y->amount - pair->k->y->amount;
                    if (sum > 0)
                        asprintf(&d->description, "ДОПЛАТА (%lld.%02lld)",
                                 sum / 100, sum % 100);
                    else if (sum < 0)
                        asprintf(&d->description, "ВЫПЛАТА (%lld.%02lld)",
                                 -sum / 100, -sum % 100);
                    else
                        asprintf(&d->description, "ПЕРЕОФОРМЛЕНИЕ (0.00)");
                    if (pair->description == NULL)
                        pair->description = strdup(d->description);

                    /* Снимаем pair с возможной старой группы (как в C#) */
                    if (pair->group != NULL) {
                        for (list_item_t *x = pair->group->head; x; ) {
                            list_item_t *next = x->next;
                            if (x->obj == pair) {
                                if (x->prev) x->prev->next = x->next;
                                else         pair->group->head = x->next;
                                if (x->next) x->next->prev = x->prev;
                                else         pair->group->tail = x->prev;
                                pair->group->count--;
                                free(x);
                                break;
                            }
                            x = next;
                        }
                    }

                    d->group = list_create(NULL);
                    list_add(d->group, d);
                    list_add(d->group, pair);
                    pair->group = d->group;
                    continue;
                }
            }

            /* 1b. Одиночке назначаем имя (группу пока не трогаем) */
            if (d->k->y->op != '-') {
                if (d->k->y->repayment != '\x0'
                    && d->k->y->prev_blank_nr[0] == 0)
                    d->name = strdup("ГАШЕНИЕ ВОЗВРАТА");
                else
                    d->name = strdup("ОФОРМЛЕНИЕ");
            } else {
                if (d->k->y->repayment != '\x0')
                    d->name = d->k->y->prev_blank_nr[0] == 0
                              ? strdup("ВОЗВРАТ") : strdup("ВСПП");
                else
                    d->name = strdup("ГАШЕНИЕ");
            }
        }
    }

    /* ---------- ПРОХОД 2: группировка по invoice (C), только для одиночек ---------- */
    for (int i = 0; i < MAX_SUB_CART; i++) {
        SubCart *val = &cart.sc[i];
        for (list_item_t *li = val->documents.head; li; li = li->next) {
            D *d = LIST_ITEM(li, D);
            if (d->k->y == NULL || d->group != NULL || d->k->c == 0)
                continue;

            d->group = list_create(NULL);
            list_add(d->group, d);

            for (list_item_t *lj = val->documents.head; lj; lj = lj->next) {
                D *v = LIST_ITEM(lj, D);
                if (v == d || v->k->y == NULL) continue;
                if (v->group != NULL) continue;
                if (v->k->c != d->k->c) continue;
                v->group = d->group;
                list_add(d->group, v);
            }
        }
    }

    /* ---------- ПРОХОД 3: остальные  по name + bank_dt ---------- */
    for (int i = 0; i < MAX_SUB_CART; i++) {
        SubCart *val = &cart.sc[i];
        for (list_item_t *li = val->documents.head; li; li = li->next) {
            D *d = LIST_ITEM(li, D);
            if (d->k->y == NULL || d->group != NULL)
                continue;

            d->group = list_create(NULL);
            list_add(d->group, d);
            cart_foreach_document(d, (doc_func_t)other_action);
        }
    }
}
/* ======================= Sub-cart ordering ================================
 *
 * Реализует логику CartBuilder.GetSubCarts:
 *   1) сортировка подкорзин по ключу (type + pending + all-u);
 *   2) если b_o задан ? переупорядочивание:
 *        firstPart ? orderedPart (по b_o) ? otherPart;
 *   3) внутри каждой подкорзины сортировка документов по (dt, d).
 *
 * Порядок сохраняется в cart.ordered / cart.ordered_count.
 */

/* "pending" в C#-ключе сортировки ? это именно K.State != None (в C: bank_state). */
static bool sc_has_pending_bank(SubCart *sc)
{
    for (list_item_t *li = sc->documents.head; li; li = li->next) {
        D *d = LIST_ITEM(li, D);
        if (d->k->bank_state != BANK_STATE_NONE)
            return true;
    }
    return false;
}

/* "Any(d => d.K.U == null)" ? есть ли хотя бы один документ без U. */
static bool sc_has_unprocessed(SubCart *sc)
{
    for (list_item_t *li = sc->documents.head; li; li = li->next) {
        D *d = LIST_ITEM(li, D);
        if (doc_no_is_empty(&d->k->u))
            return true;
    }
    return false;
}

/* Ключ сортировки, как в C#:
 *   (int)Type + (has pending bank ? 0 : 10) + (has unprocessed U ? 0 : 100)
 */
static int sc_sort_key(SubCart *sc)
{
    int key = (int)(sc->type - 'A');
    if (!sc_has_pending_bank(sc))    key += 10;
    if (!sc_has_unprocessed(sc))     key += 100;
    return key;
}

/* Стабильная сортировка SubCart* по ключу. n ? MAX_SUB_CART, пузырёк с
 * фиксированным порядком достаточен. */
static void sc_sort(SubCart **arr, size_t n)
{
    for (size_t i = 1; i < n; i++) {
        SubCart *x = arr[i];
        int kx = sc_sort_key(x);
        size_t j = i;
        while (j > 0 && sc_sort_key(arr[j - 1]) > kx) {
            arr[j] = arr[j - 1];
            j--;
        }
        arr[j] = x;
    }
}

/* OrderedSubCarts в C#:
 *   { NonCashItems('D'), FastPaymentItems('E'),
 *     RefundNonCashItems('F'), CancelRefundNonCashItems('G') }
 */
static bool sc_is_ordered_type(char t)
{
    return t == 'D' || t == 'E' || t == 'F' || t == 'G';
}

/* Разбор b_o ("D;E;F;G") в массив букв.
 * Возвращает количество токенов (0 ? если b_o пуст). */
static size_t parse_subcart_order(char *out, size_t out_max)
{
    size_t n = 0;
    if (_ad == NULL || _ad->b_o == NULL)
        return 0;
    const char *p = _ad->b_o;
    while (*p && n < out_max) {
        while (*p == ';') p++;
        if (*p == 0) break;
        out[n++] = *p++;
        while (*p && *p != ';') p++;
    }
    return n;
}

/* Позиция типа в пользовательском порядке. -1, если типа в order нет. */
static int subcart_order_index(char type, const char *order, size_t order_len)
{
    for (size_t i = 0; i < order_len; i++)
        if (order[i] == type)
            return (int)i;
    return -1;
}

/* Переупорядочивание по b_o (эквивалент SubCartOrder). Точная копия
 * алгоритма C#:
 *
 *   stage = 0
 *   for sc in sorted:
 *       if !OrderedSubCarts.Contains(sc.Type):
 *           if stage == 0: firstPart.Add(sc)
 *           else:          stage = 2
 *       else:
 *           if stage == 0 || stage == 1:
 *               stage = 1
 *               orderedPart.Add(sc)
 *       if stage == 2:
 *           otherPart.Add(sc)
 *
 *   orderedPart.OrderBy(IndexOf(SubCartOrder, Type))
 *   result = firstPart + orderedPart + otherPart
 */
static void sc_apply_subcart_order(SubCart **arr, size_t n,
                                   SubCart **out, size_t *out_n)
{
    char order[MAX_SUB_CART];
    size_t order_len = parse_subcart_order(order, MAX_SUB_CART);

    if (order_len == 0) {
        memcpy(out, arr, n * sizeof(SubCart *));
        *out_n = n;
        return;
    }

    SubCart *first_part[MAX_SUB_CART];   size_t fn = 0;
    SubCart *ordered_part[MAX_SUB_CART]; size_t on = 0;
    SubCart *other_part[MAX_SUB_CART];   size_t xn = 0;

    int stage = 0;
    for (size_t i = 0; i < n; i++) {
        SubCart *sc = arr[i];
        if (!sc_is_ordered_type(sc->type)) {
            if (stage == 0) {
                first_part[fn++] = sc;
            } else {
                stage = 2;
            }
        } else {
            if (stage == 0 || stage == 1) {
                stage = 1;
                ordered_part[on++] = sc;
            }
        }
        if (stage == 2) {
            other_part[xn++] = sc;
        }
    }

    /* stable sort ordered_part[] по индексу в order[] */
    for (size_t i = 1; i < on; i++) {
        SubCart *x = ordered_part[i];
        int kx = subcart_order_index(x->type, order, order_len);
        size_t j = i;
        while (j > 0 &&
               subcart_order_index(ordered_part[j - 1]->type,
                                   order, order_len) > kx) {
            ordered_part[j] = ordered_part[j - 1];
            j--;
        }
        ordered_part[j] = x;
    }

    size_t m = 0;
    for (size_t i = 0; i < fn; i++) out[m++] = first_part[i];
    for (size_t i = 0; i < on; i++) out[m++] = ordered_part[i];
    for (size_t i = 0; i < xn; i++) out[m++] = other_part[i];
    *out_n = m;
}

/* =================== Document ordering inside SubCart ==================== */

/* C#: Items.OrderBy(d => d.K.Dt).ThenBy(d => d.K.D) */
static int cmp_doc_dt_d(const void *a, const void *b)
{
    const D *x = *(const D *const *)a;
    const D *y = *(const D *const *)b;

    if (x->k->dt < y->k->dt) return -1;
    if (x->k->dt > y->k->dt) return 1;

    const char *sx = x->k->d.s ? x->k->d.s : "";
    const char *sy = y->k->d.s ? y->k->d.s : "";
    return strcmp(sx, sy);
}

/* Пересортировать sc->documents. Ничего не аллоцируем: собираем массив
 * D*, qsort, потом перезаписываем obj в существующих узлах списка. */
static void sc_sort_documents(SubCart *sc)
{
    size_t n = sc->documents.count;
    if (n < 2)
        return;

    D **arr = (D **)malloc(n * sizeof(D *));
    if (arr == NULL)
        return;

    size_t i = 0;
    for (list_item_t *li = sc->documents.head; li; li = li->next)
        arr[i++] = LIST_ITEM(li, D);

    qsort(arr, n, sizeof(D *), cmp_doc_dt_d);

    i = 0;
    for (list_item_t *li = sc->documents.head; li; li = li->next)
        li->obj = arr[i++];

    free(arr);
}

static bool sc_in_process(SubCart *sc)
{
    for (list_item_t *li = sc->documents.head; li; li = li->next) {
        D *d = LIST_ITEM(li, D);
        if (d->k->print_state != PRINT_STATE_NONE ||
            d->k->bank_state == BANK_STATE_SUCCESS)
            return true;
        for (list_item_t *lj = d->related.head; lj; lj = lj->next) {
            K *k = LIST_ITEM(lj, K);
            if (k->print_state != PRINT_STATE_NONE ||
                k->bank_state == BANK_STATE_SUCCESS)
                return true;
        }
    }
    return false;
}

static void sc_move_printing_first(SubCart **arr, size_t n)
{
    SubCart *tmp[MAX_SUB_CART];
    size_t m = 0;

    /* сначала  подкорзины с печатью (порядок сохраняется) */
    for (size_t i = 0; i < n; i++)
        if (sc_in_process(arr[i])) {
            printf("SC_IN_PROCESS: true\n");
            tmp[m++] = arr[i];
        }

    /* затем все остальные, в прежнем порядке */
    for (size_t i = 0; i < n; i++)
        if (!sc_in_process(arr[i])) {
            printf("SC_IN_PROCESS: false\n");
            tmp[m++] = arr[i];
        }

    memcpy(arr, tmp, n * sizeof(SubCart *));
}


/* ========================== Public entry point =========================== */

/*
 * Построить порядок подкорзин и отсортировать документы внутри каждой.
 * Вызывать после cart_set_groups() в конце cart_build().
 */
void cart_order(void)
{
    cart.ordered_count = 0;

    SubCart *tmp[MAX_SUB_CART];
    size_t n = 0;
    for (int i = 0; i < MAX_SUB_CART; i++) {
        if (cart.sc[i].documents.count > 0)
            tmp[n++] = &cart.sc[i];
    }

    /* 1) базовый ключ (type + pending bank + any U == null) */
    sc_sort(tmp, n);

    /* 2) переупорядочивание по b_o (SubCartOrder) */
    sc_apply_subcart_order(tmp, n, cart.ordered, &cart.ordered_count);
    
    /* 3) НОВОЕ: подкорзины с идущей печатью  всегда вперёд */
    sc_move_printing_first(cart.ordered, cart.ordered_count);

    /* 4) сортировка документов внутри подкорзин */
    for (size_t i = 0; i < cart.ordered_count; i++)
        sc_sort_documents(cart.ordered[i]);
}

void cart_build()
{
	cart_clear();
	for (list_item_t *li1 = _ad->clist.head; li1; li1 = li1->next) {
		C *c = LIST_ITEM(li1, C);
		for (list_item_t *li2 = c->klist.head; li2; li2 = li2->next) {
			K *k = LIST_ITEM(li2, K);

			add_k_to_sub_cart(c, k);
		}
	}
	
    cart_set_groups();
    cart_order();
}

void get_subcart_documents(char type, list_t *documents, const char *doc_no)
{
	int index = SUB_CART_INDEX(type);
	for (list_item_t *li1 = cart.sc[index].documents.head; li1; li1 = li1->next) {
		D *d = LIST_ITEM(li1, D);
		if (strcmp2(d->k->d.s, doc_no) == 0)
		{
			list_add(documents, d);
		}
	}
}

void process_non_cash_documents(list_t *documents, int invoice)
{
	for (list_item_t *li1 = documents->head; li1; li1 = li1->next) {
		D *d = LIST_ITEM(li1, D);
		for (list_item_t *li2 = d->related.head; li2; li2 = li2->next) {
			K *k = LIST_ITEM(li2, K);
			k->c = invoice;
			list_add(&_ad->archive_items, k);
			AD_remove_K(k);
		}
	}
	AD_archive_save();
	AD_save();
}

bool sub_cart_items_disabled(SubCart *sc)
{
    for (list_item_t *li = sc->documents.head; li; li = li->next) {
        D *d = LIST_ITEM(li, D);
        if (d->k->bank_state != BANK_STATE_NONE
            || d->k->print_state != PRINT_STATE_NONE
            || d->k->check_state)
            return true;
        for (list_item_t *lj = d->related.head; lj; lj = lj->next) {
            K *k = LIST_ITEM(lj, K);
            if (k->print_state == PRINT_STATE_PRINTING)
                return true;
        }
    }
    return false;
}


bool sub_cart_is_mirror_k(K *x, K *y)
{
    return doc_no_compare(&x->d, &y->d) == 0
        && K_calc_total_sum(x) == K_calc_total_sum(y);
}
