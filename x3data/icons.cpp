/* Работа с пиктограммами БПУ/ККТ. (c) gsr 2015-2016, 2019, 2022, 2024, 2026 */

#include <cstring>
#include <sys/stat.h>
#include <sys/types.h>
#include <dirent.h>
#include <fcntl.h>
#include <regex.h>
#include <zlib.h>
#include "gui/scr.h"
#include "kkt/cmd.h"
#include "kkt/fdo.h"
#include "kkt/io.h"
#include "kkt/kkt.h"
#include "x3data/bmp.h"
#include "x3data/icons.h"
#include "x3data/icons.hpp"
#include "x3data/patterns.h"
#include "express.h"
#include "paths.h"
#include "sterm.h"
#include "termlog.h"
#include "transport.h"
#include "xbase64.h"

bool IconInfo::parse(const char *name)
{
	if (name == NULL)
		return false;
	size_t len = strlen(name);
	if (len == 0)
		return false;
	char *nm = new char[len + 1];
	for (size_t i = 0; i <= len; i++)
		nm[i] = (i < len) ? toupper(name[i]) : 0;
	bool ret = false;
	static const char *bmp_ext = ".BMP";
	int nr;
	char ext[5], pr, ch;
	int y, d;
	if (sscanf(nm, "%c%2d%2d%3d%4s%c", &pr, &nr, &y, &d, ext, &ch) == 5){
		pr = toupper(pr);
		if (((pr == 'Y') || (pr == 'Z')) && isNrValid(nr) &&
				(strcmp(ext, bmp_ext) == 0) && (y > 14) && (d > 0) && (d < 367)){
			struct tm tm;
			tm.tm_year = 100 + y;
			tm.tm_mon = 0;
			tm.tm_mday = d;
			tm.tm_hour = tm.tm_min = tm.tm_sec = 0;
			tm.tm_isdst = -1;
			time_t t = mktime(&tm);
			if (t != -1){
				_prefix = pr;
				_date = t;
				ret = true;
			}
		}
	}
	if (ret){
		_nr = nr;
		_id = nrToId(nr);
		_name.assign(nm, len - 4);
	}
	delete [] nm;
	return ret;
}

bool IconInfo::parse(const uint8_t *data, size_t len)
{
	if ((data == NULL) || (len == 0))
		return false;
	bool ret = false;
	int nr = 0;
	char nm[SPRN_MAX_ICON_NAME_LEN + 1];
	char pr, ch;
	int y, d;
	if (sscanf((const char *)data, "<%c%2d%2d%3d%c", &pr, &nr, &y, &d, &ch) == 5){
		pr &= ~0x20;
		if (((pr == 'Y') || (pr == 'Z')) && (ch == '>') && isNrValid(nr) && (y > 14) && (d > 0) && (d < 367)){
			snprintf(nm, ASIZE(nm), "%c%.2d%.2d%.3d", pr, nr, y, d);
			struct tm tm;
			tm.tm_year = 100 + y;
			tm.tm_mon = 0;
			tm.tm_mday = d;
			tm.tm_hour = tm.tm_min = tm.tm_sec = 0;
			tm.tm_isdst = -1;
			time_t t = mktime(&tm);
			if (t != -1){
				_prefix = pr;
				_date = t;
				ret = true;
			}
		}
	}
	if (ret){
		_nr = nr;
		_id = nrToId(nr);
		_name.assign(nm);
	}
	return ret;
}

/* Список пиктограмм, полученный из "Экспресс" */
static list<IconInfo> x3_icons_sprn;
static list<IconInfo> x3_icons_kkt;

bool has_x3_icons()
{
	return !x3_icons_sprn.empty() || !x3_icons_kkt.empty();
}

void clr_x3_icons()
{
	x3_icons_kkt.clear();
	x3_icons_sprn.clear();
}

static list<IconInfo> icons_to_create_sprn;
static list<IconInfo>::const_iterator icons_to_create_sprn_ptr = icons_to_create_sprn.cbegin();

static list<IconInfo> icons_to_create_kkt;
static list<IconInfo>::const_iterator icons_to_create_kkt_ptr = icons_to_create_kkt.cbegin();

static inline void clr_icon_lst_sprn()
{
	icons_to_create_sprn.clear();
	icons_to_create_sprn_ptr = icons_to_create_sprn.cbegin();
}

static inline void clr_icon_lst_kkt()
{
	icons_to_create_kkt.clear();
	icons_to_create_kkt_ptr = icons_to_create_kkt.cbegin();
}

static inline void clr_icon_lists()
{
	clr_icon_lst_sprn();
	clr_icon_lst_kkt();
}

bool need_icons_sync_sprn()
{
	return !icons_to_create_sprn.empty();
}

bool need_icons_sync_kkt()
{
	return !icons_to_create_kkt.empty();
}

static regex_t reg;

static int icon_selector(const struct dirent *entry)
{
	return regexec(&reg, entry->d_name, 0, NULL, 0) == REG_NOERROR;
}

/* Поиск на диске пиктограмм по регулярному выражению */
static bool find_stored_icons(list<IconInfo> &stored_icons, const char *pattern)
{
	if (pattern == NULL)
		return false;
	else if (!create_folder_if_need(ICONS_FOLDER)){
		log_err("Каталог " ICONS_FOLDER " не существует и не может быть создан.");
		return false;
	}
	int rc = regcomp(&reg, pattern, REG_EXTENDED | REG_NOSUB);
	if (rc != REG_NOERROR){
		log_err("Ошибка компиляции регулярного выражения для '%s': %d.", pattern, rc);
		return false;
	}
	struct dirent **names;
	int n = scandir(ICONS_FOLDER, &names, icon_selector, alphasort);
	if (n == -1){
		log_sys_err("Ошибка поиска пиктограмм в каталоге " ICONS_FOLDER ":");
		regfree(&reg);
		return false;
	}
	bool ret = false;
	for (int i = 0; i < n; i++){
		static char path[PATH_MAX];
		snprintf(path, ASIZE(path), ICONS_FOLDER "/%s", names[i]->d_name);
		IconInfo gi;
		if (gi.parse(names[i]->d_name)){
			stored_icons.push_back(gi);
			ret = true;
		}
	}
	free(names);
	regfree(&reg);
	return ret;
}

/* Поиск на диске пиктограмм для БПУ */
static bool find_stored_icons_sprn(list<IconInfo> &stored_icons)
{
	stored_icons.clear();
	find_stored_icons(stored_icons, "^Z[0-9]{7}\\.[Bb][Mm][Pp]$");
	return !stored_icons.empty();
}

/* Поиск на диске пиктограмм для ККТ */
static bool find_stored_icons_kkt(list<IconInfo> &stored_icons)
{
	stored_icons.clear();
	find_stored_icons(stored_icons, "^Y[0-9]{7}\\.[Bb][Mm][Pp]$");
	return !stored_icons.empty();
}

/*
 * Создание списков пиктограмм для закачки/удаления на основании списка
 * из "Экспресс" и файлов на диске.
 */
static void check_stored_icons(const list<IconInfo> &x3_icons, list<IconInfo> &icons_to_create,
	bool (*find_fn)(list<IconInfo> &))
{
	icons_to_create.clear();
/* Создаём список пиктограмм, хранящихся в терминале */
	list<IconInfo> stored_icons;
	find_fn(stored_icons);
/* Ищем пиктограммы для закачки */
	for (const auto &p : x3_icons){
		bool found = false;
		for (const auto &p1 : stored_icons){
			if (p1.id() != p.id())
				;
			else if (p.isSameDate(p1)){
				found = true;
				break;
			}
		}
		if (!found)
			icons_to_create.push_back(p);
	}
}

/* Создание списка пиктограмм для БПУ */
static inline void check_stored_icons_sprn(const list<IconInfo> &x3_icons)
{
	check_stored_icons(x3_icons, icons_to_create_sprn, find_stored_icons_sprn);
}

/* Создание списка пиктограмм для ККТ */
static inline void check_stored_icons_kkt(const list<IconInfo> &x3_icons)
{
	check_stored_icons(x3_icons, icons_to_create_kkt, find_stored_icons_kkt);
}

/* Поиск в абзаце ответа идентификаторов пиктограмм для БПУ/ККТ */
static bool check_x3_icons(const uint8_t *data, size_t len, list<IconInfo> &x3_icons_sprn,
	list<IconInfo> &x3_icons_kkt)
{
	if ((data == NULL) || (len == 0))
		return false;
	x3_icons_sprn.clear();
	x3_icons_kkt.clear();
	for (size_t i = 0; (data[i] == 0x3c) && ((i + 1) < len); i++){
		const uint8_t *p = (const uint8_t *)memchr(data + i + 1, 0x3e, len - i - 1);
		if (p == NULL)
			break;
		IconInfo gi;
		if (gi.parse(data + i, len - 1)){
			if (gi.prefix() == "Z")
				x3_icons_sprn.push_back(gi);
			else if (gi.prefix() == "Y")
				x3_icons_kkt.push_back(gi);
		}
		i += p - (data + i);
	}
	return !x3_icons_sprn.empty() || !x3_icons_kkt.empty();
}

bool check_x3_icons(const uint8_t *data, size_t len)
{
	bool ret = check_x3_icons(data, len, x3_icons_sprn, x3_icons_kkt);
	if (ret){
		check_stored_icons_sprn(x3_icons_sprn);
		check_stored_icons_kkt(x3_icons_kkt);
	}
	return ret;
}

/* Максимальный размер буфера сжатой пиктограммы */
static const size_t MAX_COMPRESSED_ICON_LEN = 65536;
/* Буфер для приёма сжатой пиктограммы */
static uint8_t icon_buf[MAX_COMPRESSED_ICON_LEN];
/* Текущий размер принятых данных сжатой пиктограммы */
static size_t icon_buf_idx = 0;
/* Максимальный размер данных изображения */
static const size_t MAX_BMP_DATA_LEN = 524288;		/* 512K */

/* Автозапрос для получения пиктограммы по частям */
static uint8_t icon_auto_req[REQ_BUF_LEN];
/* Длина автозапроса */
static size_t icon_auto_req_len = 0;

/* Минимальная ширина пиктограммы в мм */
#define ICON_MIN_WIDTH		1
/* Максимальная ширина пиктограммы в мм */
#define ICON_MAX_WIDTH		80
/* Минимальная высота пиктограммы в мм */
#define ICON_MIN_HEIGHT		1
/* Максимальная высота пиктограммы в мм */
#define ICON_MAX_HEIGHT		80

/* Проверка заголовка пиктограммы */
static bool check_icon_header(const struct pic_header *hdr, uint8_t id)
{
	bool ret = false;
	if (hdr == NULL)
		log_err("hdr = NULL");
	else if (hdr->hdr_len != sizeof(*hdr))
		log_err("Несоответствие длины пиктограммы.");
	else if (hdr->id != id)
		log_err("Несоответствие идентификатора пиктограммы.");
	else if ((hdr->w < ICON_MIN_WIDTH) || (hdr->w > ICON_MAX_WIDTH))
		log_err("Неправильная ширина пиктограммы.");
	else if ((hdr->h < ICON_MIN_HEIGHT) || (hdr->h > ICON_MAX_HEIGHT))
		log_err("Неправильная высота пиктограммы.");
	else if (!IconInfo::isIdValid(hdr->id))
		log_err("Неправильный идентификатор пиктограммы.");
	else if ((hdr->data_len == 0) || (hdr->data_len > MAX_COMPRESSED_ICON_LEN))
		log_err("Неправильная длина данных пиктограммы.");
	else{
		ret = true;
		for (size_t i = 0; i < sizeof(hdr->name); i++){
			char ch = hdr->name[i];
			if (ch == 0)
				break;
			else if (ch < 0x20){
				log_err("Неправильное имя пиктограммы.");
				ret = false;
				break;
			}
		}
	}
	return ret;
}

/* Отправка начального запроса на получение пиктограммы */
static void send_icon_request(const IconInfo &icon)
{
	int offs = get_req_offset();
	req_len = offs;
	req_len += snprintf((char *)req_buf + req_len, ASIZE(req_buf) - req_len,
		"P55TR(EXP.DATA.MAKET   %-8s)000000000", icon.name().c_str());
	set_scr_request(req_buf + offs, req_len - offs, true);
	wrap_text();
}

/* Отправка автозапроса для получения пиктограммы */
static void send_icon_auto_request()
{
	req_len = get_req_offset();
	memcpy(req_buf + req_len, icon_auto_req, icon_auto_req_len);	/* FIXME */
	set_scr_request(icon_auto_req, icon_auto_req_len, true);
	req_len += icon_auto_req_len;
	wrap_text();
}

/* Декодирование пиктограммы, распаковка и сохранение в файле на диске */
static bool store_icon(const IconInfo &gi)
{
	if (icon_buf_idx == 0){
		log_err("Буфер данных пуст.");
		return false;
	}
	size_t len = 0;
	if (!xbase64_decode(icon_buf, icon_buf_idx, icon_buf, icon_buf_idx, &len) || (len == 0)){
		log_err("Ошибка декодирования данных.");
		return false;
	}
	BITMAPFILEHEADER bmp_hdr;
	size_t l = sizeof(bmp_hdr);
	int rc = uncompress((uint8_t *)&bmp_hdr, &l, icon_buf, len);
	if ((rc != Z_OK) && (rc != Z_BUF_ERROR)){
		log_err("Ошибка распаковки (%d).", rc);
		return false;
	}else if ((bmp_hdr.bfType != 0x4d42) || (bmp_hdr.bfSize == 0)){
		log_err("Неверный формат заголовка BMP (bfType = 0x%.hx; bfSize = %u; bfOffBits = %u).",
			bmp_hdr.bfType, bmp_hdr.bfSize, bmp_hdr.bfOffBits);
		return false;
	}
	size_t bmp_len = bmp_hdr.bfSize;
	if (bmp_len > MAX_BMP_DATA_LEN){
		log_err("Размер файла BMP (%u) превышает максимально допустимый (%u).",
			bmp_len, MAX_BMP_DATA_LEN);
		return false;
	}
	const unique_ptr<uint8_t[]> bmp_data = make_unique<uint8_t[]>(bmp_len);
	rc = uncompress(bmp_data.get(), &bmp_len, icon_buf, len);
	if (rc != Z_OK){
		log_err("Ошибка распаковки BMP (%d).", rc);
		return false;
	}
	char path[PATH_MAX];
	snprintf(path, ASIZE(path), ICONS_FOLDER "/%s.BMP", gi.name().c_str());
	int fd = open(path, O_WRONLY | O_TRUNC | O_CREAT, S_IWUSR | S_IRUSR | S_IRGRP | S_IROTH);
	if (fd == -1){
		log_sys_err("Ошибка создания файла %s:", path);
		return false;
	}
	bool ret = false;
	rc = write(fd, bmp_data.get(), bmp_len);
	if (rc == bmp_len)
		ret = true;
	else if (rc == -1)
		log_sys_err("Ошибка записи в файл %s:", path);
	else
		log_err("В %s вместо %u записано %d байт.", path, bmp_len, rc);
	close(fd);
	if (!ret)
		unlink(path);
	return ret;
}

/* Вызывается после получения ответа на запрос пиктограммы БПУ/ККТ */
void on_response_icon(void)
{
	icon_auto_req_len = 0;
	static char err_msg[1024];
	err_msg[0] = 0;
/* 0 -- данные пиктограммы; 1 -- другой ответ, обработка не требуется; 2 -- другой ответ, требуется обработка */
	int non_icon_resp = 0;
	set_term_state(st_resp);
	int icon_para = -1, req_para = -1;
	size_t icon_len = 0, req_len = 0;
	if (find_pic_data(&icon_para, &req_para) && (icon_para != -1)){
		icon_len = handle_para(icon_para);
		if (icon_len > (ASIZE(icon_buf) - icon_buf_idx)){
			snprintf(err_msg, ASIZE(err_msg), "Переполнение буфера данных пиктограммы.");
			non_icon_resp = 1;
		}else if (icon_len > 0){
			memcpy(icon_buf + icon_buf_idx, text_buf, icon_len);
			icon_buf_idx += icon_len;
			if (req_para != -1){
				req_len = handle_para(req_para);
				if (req_len > 0){
					memcpy(icon_auto_req, text_buf, req_len);
					icon_auto_req_len = req_len;
					send_icon_auto_request();
				}
			}else if (req_type == req_icon_sprn){
				store_icon(*icons_to_create_sprn_ptr++);
				icon_buf_idx = 0;
				if (icons_to_create_sprn_ptr == icons_to_create_sprn.cend()){
					x3data_sync_ok |= X3_SYNC_SPRN_ICONS;
					sync_icons_kkt();
				}else
					send_icon_request(*icons_to_create_sprn_ptr);
			}else if (req_type == req_icon_kkt){
				store_icon(*icons_to_create_kkt_ptr++);
				icon_buf_idx = 0;
				if (icons_to_create_kkt_ptr == icons_to_create_kkt.cend()){
					x3data_sync_ok |= X3_SYNC_KKT_ICONS;
					sync_patterns();
				}else
					send_icon_request(*icons_to_create_kkt_ptr);
			}
		}else{
			snprintf(err_msg, ASIZE(err_msg), "Получены данные пиктограммы нулевой длины.");
			non_icon_resp = 1;
		}
	}else{
		snprintf(err_msg, ASIZE(err_msg), "Не найдены данные пиктограммы.");
		non_icon_resp = 2;
	}
	if ((err_msg[0] != 0) || (non_icon_resp != 0)){
		if (req_type == req_icon_sprn)
			x3data_sync_fail |= X3_SYNC_SPRN_ICONS;
		else if (req_type == req_icon_kkt)
			x3data_sync_fail |= X3_SYNC_KKT_ICONS;
	}
	if (err_msg[0] != 0){
		log_err(err_msg);
		icon_buf_idx = 0;
	}
	if (non_icon_resp != 0){
		req_type = req_regular;
		x3data_sync_report_dlg();
		if (non_icon_resp == 2)
			execute_resp();
	}
}

/* Удаление пиктограммы с диска */
static bool remove_icon(const IconInfo &gi)
{
	static char path[PATH_MAX];
	snprintf(path, ASIZE(path), ICONS_FOLDER "/%s.BMP", gi.name().c_str());
	bool ret = unlink(path) == 0;
	if (ret)
		log_dbg("Пиктограмма %s удалена.", path);
	else
		log_sys_err("Ошибка удаления пиктограммы %s:", path);
	return ret;
}

/* Удаление пиктограмм с диска */
template <typename container>
static int remove_icons(const container &icons_to_remove)
{
	int ret = 0;
	for (const auto &p : icons_to_remove){
		if (remove_icon(p))
			ret++;
	}
	return ret;
}

/* Начало синхронизации пиктограмм с "Экспресс" */
static bool sync_icons(list<IconInfo> &icons_to_create)
{
	if (need_icons_sync() && !icons_to_create.empty())
		send_icon_request(icons_to_create.front());
	return true;
}

bool sync_icons_sprn()
{
	bool ret = true;
	if (need_icons_sync_sprn()){
		req_type = req_icon_sprn;
		icons_to_create_sprn_ptr = icons_to_create_sprn.cbegin();
		ret = sync_icons(icons_to_create_sprn);
	}else
		ret = sync_icons_kkt();
	return ret;
}

bool sync_icons_kkt()
{
	bool ret = true;
	if (need_icons_sync_kkt()){
		req_type = req_icon_kkt;
		icons_to_create_kkt_ptr = icons_to_create_kkt.cbegin();
		ret = sync_icons(icons_to_create_kkt);
	}else
		ret = sync_patterns();
	return ret;
}

/* Удаление ненужных пиктограмм */
static int adjust_stored_icons(const list<IconInfo> &x3_icons, bool (*find_fn)(list<IconInfo> &))
{
	log_dbg("%d x3_icons.", x3_icons.size());
	int ret = 0;
	list<IconInfo> stored_icons;
	find_fn(stored_icons);
	std::map<uint8_t, vector<IconInfo>> icons;
/* Создаём список пиктограмм на диске с учётом повторяющихся идентификаторов */
	for (const auto &p : stored_icons){
		uint8_t id = p.id();
		auto pp = icons.find(id);
		if (pp == icons.end())
			icons[id].push_back(p);
		else
			pp->second.push_back(p);
	}
/* Сортируем списки пиктограмм для каждого идентификатора по убыванию даты */
	for (auto &p : icons){
		if (p.second.size() > 1)
			sort(p.second.begin(), p.second.end(), [](const auto &a, const auto &b){
				return a.isNewer(b);
				});
	}
/* Удаляем ненужные элементы */
	for (auto &p : icons){
		auto &v = p.second;
		auto px3 = find_if(x3_icons.begin(), x3_icons.end(), [p](const auto &gi){
			return gi.id() == p.first;});
		if (px3 == x3_icons.end())
			v.erase(v.begin());
		else{
			auto pp = find_if(v.begin(), v.end(), [px3](const auto &gi){
				return gi.isSameDate(*px3);});
			if (pp == v.end())
				v.erase(v.begin());
			else
				v.erase(pp);
		}
		if (!v.empty())
			ret += remove_icons(v);
	}
	return ret;
}

static inline int adjust_stored_icons_sprn()
{
	return adjust_stored_icons(x3_icons_sprn, find_stored_icons_sprn);
}

static inline int adjust_stored_icons_kkt()
{
	return adjust_stored_icons(x3_icons_kkt, find_stored_icons_kkt);
}

int adjust_stored_icons()
{
	int ret = 0;
	ret += adjust_stored_icons_sprn();
	ret += adjust_stored_icons_kkt();
	return ret;
}

/* Получение списка пиктограмм из БПУ */
static bool find_sprn_icons(list<IconInfo> &sprn_icons)
{
	bool ret = false;
	sprn_icons.clear();
	int sprn_type = sprn_get_type();
	if (sprn_type == SPRN_SPECTRUM){
		static struct pic_header icons[SPRN_MAX_ICONS];
		size_t len = sizeof(icons);
		if (sprn_get_icon_lst((uint8_t *)icons, &len) == SPRN_RET_OK){
			size_t n = len / sizeof(*icons);
			for (int i = 0; i < n; i++){
				struct pic_header *hdr = icons + i;
				char name[SPRN_MAX_ICON_NAME_LEN + 1];
				strncpy(name, (const char *)hdr->name, SPRN_MAX_ICON_NAME_LEN);
				name[SPRN_MAX_ICON_NAME_LEN] = 0;
				IconInfo ii;
				if (ii.parse(name))
					sprn_icons.push_back(ii);
			}
			ret = true;
		}else
			log_err("Ошибка получения пиктограмм из БПУ.");
	}else if (sprn_type == SPRN_VIDEOTON){
		static char names[SPRN_MAX_PICS * (SPRN_MAX_PIC_NAME_LEN + 1)];
		size_t len = sizeof(names);
		if (sprn_get_icon_lst((uint8_t *)names, &len) == SPRN_RET_OK){
			const char *name = names;
			for (int i = 0; (len > 0) && (i < SPRN_MAX_PICS); i++){
				IconInfo ii;
				if (ii.parse(name))
					sprn_icons.push_back(ii);
				size_t l = strlen(name) + 1;
				name += l;
				if (l > len)
					len = 0;
				else
					len -= l;
			}
			ret = true;
		}else
			log_err("Ошибка получения пиктограмм из БПУ.");
	}else
		log_err("Неизвестный тип БПУ: %d.", sprn_type);
	if (ret)
		log_dbg("Количество пиктограмм в БПУ: %zu.", sprn_icons.size());
	return ret;
}

/* Создание списка пиктограмм БПУ для загрузки и удаления */
static void check_sprn_icons(const list<IconInfo> &stored_icons, list<IconInfo> &icons_to_load,
	list<IconInfo> &icons_to_erase)
{
	icons_to_load.clear();
	icons_to_erase.clear();
/* Создаём список пиктограмм в БПУ */
	list<IconInfo> sprn_icons;
	if (!find_sprn_icons(sprn_icons))
		return;
/* Ищем пиктограммы для загрузки */
	for (const auto &p : stored_icons){
		auto p1 = find_if(sprn_icons.cbegin(), sprn_icons.cend(),
			[p](const IconInfo &ii) {return ii.id() == p.id();});
		if (p1 == sprn_icons.end())
			icons_to_load.push_back(p);
		else if (p.isNewer(*p1)){
			icons_to_load.push_back(p);
			icons_to_erase.push_back(*p1);
		}
	}
/* Ищем пиктограммы для удаления */
	for (const auto &p : sprn_icons){
		if (find_if(stored_icons.cbegin(), stored_icons.cend(),
				[p](const IconInfo &ii) {return ii.id() == p.id();}) == stored_icons.cend())
			icons_to_erase.push_back(p);
	}
	log_dbg("Количество пиктограмм для загрузки: %zu; для удаления: %zu.",
		icons_to_load.size(), icons_to_erase.size());
	if (!icons_to_load.empty()){
		log_dbg("Пиктограммы для загрузки:");
		for (const auto &p : icons_to_load)
			log_dbg("> %.2hhu (0x%.2hhx): %s.", p.nr(), p.id(), p.name().c_str());
	}
	if (!icons_to_erase.empty()){
		log_dbg("Пиктограммы для удаления:");
		for (const auto &p : icons_to_erase)
			log_dbg("X %.2hhu (0x%.2hhx): %s.", p.nr(), p.id(), p.name().c_str());
	}
}

/* Запись заданной пиктограммы в БПУ */
static bool write_icon_to_sprn(const IconInfo &ii, bool first, bool last)
{
	int sprn_type = sprn_get_type();
	if (sprn_type == SPRN_UNKNOWN)
		return false;
	bool ret = false;
	size_t len = 0, w = 0, h = 0;
	static char path[PATH_MAX];
	snprintf(path, ASIZE(path), ICONS_FOLDER "/%s.BMP", ii.name().c_str());
	const uint8_t *data = read_bmp(path, len, w, h, ICON_MIN_WIDTH, ICON_MAX_WIDTH,
		ICON_MIN_HEIGHT, ICON_MAX_HEIGHT);
	if (data != NULL){
		char name[SPRN_MAX_ICON_NAME_LEN + 1];
		snprintf(name, sizeof(name), "%s.BMP", ii.name().c_str());
		if (sprn_type == SPRN_SPECTRUM){
			if (load_icon_sprn(data, len, ii.id(), w, h, name,
					first, last) == SPRN_RET_OK)
				ret = true;
			else
				log_err("Ошибка загрузки пиктограммы %s в БПУ.", path);
		}else if (sprn_type == SPRN_VIDEOTON){
			if (load_pic_vtsv(data, len, ii.nr() + SPRN_MAX_GRIDS, w, h, name) == SPRN_RET_OK)
				ret = true;
			else
				log_err("Ошибка загрузки пиктограммы %s в БПУ.", path);
		}else
			log_err("Неизвестный тип БПУ: %d.", sprn_type);
	}
	return ret;
}

/* Удаление заданной пиктограммы из БПУ */
static bool erase_icon_from_sprn(const IconInfo &ii)
{
	int sprn_type = sprn_get_type();
	if (sprn_type == SPRN_UNKNOWN)
		return false;
	bool ret = false;
	if (sprn_type == SPRN_VIDEOTON){
		if (erase_pic_vtsv(ii.nr() + SPRN_MAX_GRIDS) == SPRN_RET_OK){
			log_dbg("Пиктограмма %hhu удалена из БПУ \"Видеотон\".", ii.nr());
			ret = true;
		}else
			log_err("Ошибка удаления пиктограммы %hhu из БПУ \"Видеотон\".", ii.nr());
	}else
		log_err("Неизвестный тип БПУ: %d.", sprn_type);
	return ret;
}

/* Обновление пиктограмм в БПУ "Видеотон" */
static bool update_icons_vtsv(const list<IconInfo> &icons_to_erase,
	const list<IconInfo> &icons_to_load)
{
	static char txt[64];
	size_t n = 1;
/* Сначала удаляем ненужные пиктограммы из БПУ */
	set_term_state(st_sprn_icons);
	for (const auto &p : icons_to_erase){
		snprintf(txt, sizeof(txt), "УДАЛЕНИЕ %s (%zu из %zu)", p.name().c_str(), n++,
			icons_to_erase.size());
		set_term_astate((intptr_t)txt);
		erase_icon_from_sprn(p);
	}
/* Затем загружаем новые пиктограммы в БПУ */
	n = 1;
	for (const auto &p : icons_to_load){
		snprintf(txt, sizeof(txt), "%s (%zu из %zu)", p.name().c_str(), n++,
			icons_to_load.size());
		set_term_astate((intptr_t)txt);
		write_icon_to_sprn(p, false, false);
	}
	return true;
}

/* Обновление пиктограмм в БПУ "СПЕКТР-ДС" */
static bool update_icons_sprn(const list<IconInfo> &stored_icons)
{
	static char txt[MAX_TERM_ASTATE_LEN + 1];
/* Сначала удаляем все пиктограммы из БПУ */
	set_term_state(st_sprn_icons);
	set_term_astate((intptr_t)"УДАЛЕНИЕ ВСЕХ ПИКТОГРАММ");
	if (erase_icon_all_sprn() != SPRN_RET_OK){
		log_err("Ошибка удаления пиктограмм из БПУ \"СПЕКТР-ДС\".");
		snprintf(txt, sizeof(txt), "ОШИБКА УДАЛЕНИЯ");
		set_term_astate((intptr_t)txt);
		return false;
	}
/* Затем загружаем новые пиктограммы */
	size_t n = 1;
	for (const auto &p : stored_icons){
		snprintf(txt, sizeof(txt), "%s (%zu из %zu)", p.name().c_str(), n,
			stored_icons.size());
		set_term_astate((intptr_t)txt);
		write_icon_to_sprn(p, n == 1, n == stored_icons.size());
		n++;
	}
	return true;
}

/* Обновление пиктограмм в БПУ */
bool update_sprn_icons(void)
{
	int sprn_type = sprn_get_type();
	log_dbg("sprn_type = %d.", sprn_type);
	if (sprn_type == SPRN_UNKNOWN){
		log_err("БПУ отсутствует.");
		return false;
	}
	bool ret = false;
	list<IconInfo> stored_icons, icons_to_load, icons_to_erase;
	find_stored_icons_sprn(stored_icons);
	check_sprn_icons(stored_icons, icons_to_load, icons_to_erase);
	if (!icons_to_load.empty() || !icons_to_erase.empty()){
		if (sprn_type == SPRN_SPECTRUM)
			ret = update_icons_sprn(stored_icons);
		else if (sprn_type == SPRN_VIDEOTON)
			ret = update_icons_vtsv(icons_to_erase, icons_to_load); 
		else
			log_err("Неизвестный тип БПУ: %d.", sprn_type);
	}else
		ret = true;
	set_term_state(st_input);
	return ret;
}

/* Получение списка пиктограмм из ККТ */
static bool find_kkt_icons(list<IconInfo> &kkt_icons)
{
	bool ret = false;
	kkt_icons.clear();
	size_t len = sizeof(icon_buf);
	uint8_t status = kkt_get_icon_lst(icon_buf, &len);
	if (status == KKT_STATUS_OK){
		size_t n = icon_buf[0];
		const struct pic_header *hdr = (const struct pic_header *)(icon_buf + 1);
		for (size_t i = 0; i < n; i++, hdr++){
			if (check_icon_header(hdr, hdr->id)){
				char name[SPRN_MAX_ICON_NAME_LEN + 1];
				memcpy(name, hdr->name, sizeof(hdr->name));
				name[SPRN_MAX_ICON_NAME_LEN] = 0;
				IconInfo ii;
				if (ii.parse(name))
					kkt_icons.push_back(ii);
				else
					log_err("Ошибка разбора.");
			}
		}
		ret = true;
	}else
		log_err("Ошибка получения списка пиктограмм из ККТ: 0x%.2hhx (%s).",
			status, kkt_status_str(status));
	return ret;
}

/* Создание списка пиктограмм ККТ для загрузки и удаления */
static void check_kkt_icons(const list<IconInfo> &stored_icons, list<IconInfo> &icons_to_load,
	list<IconInfo> &icons_to_erase)
{
	icons_to_load.clear();
	icons_to_erase.clear();
/* Создаём список пиктограмм в ККТ */
	list<IconInfo> kkt_icons;
	if (!find_kkt_icons(kkt_icons))
		return;
/* Ищем пиктограммы для загрузки */
	for (const auto &p : stored_icons){
		auto p1 = find_if(kkt_icons.cbegin(), kkt_icons.cend(),
			[p](const IconInfo &gi) {return gi.id() == p.id();});
		if (p1 == kkt_icons.end())
			icons_to_load.push_back(p);
		else if (p.isNewer(*p1)){
			icons_to_load.push_back(p);
			icons_to_erase.push_back(*p1);
		}
	}
/* Ищем пиктограммы для удаления */
	for (const auto &p : kkt_icons){
		if (find_if(stored_icons.cbegin(), stored_icons.cend(),
				[p](const IconInfo &gi) {return gi.id() == p.id();}) == stored_icons.cend())
			icons_to_erase.push_back(p);
	}
}

/* Запись пиктограммы в ККТ */
static bool write_icon_to_kkt(const IconInfo &ii, bool first, bool last)
{
	if (kkt == NULL)
		return false;
	bool ret = false;
	size_t len = 0, w = 0, h = 0;
	static char path[PATH_MAX];
	snprintf(path, ASIZE(path), ICONS_FOLDER "/%s.BMP", ii.name().c_str());
	const uint8_t *data = read_bmp(path, len, w, h, ICON_MIN_WIDTH, ICON_MAX_WIDTH,
		ICON_MIN_HEIGHT, ICON_MAX_HEIGHT);
	if (data != NULL){
		char name[SPRN_MAX_ICON_NAME_LEN + 1];
		snprintf(name, sizeof(name), "%s.BMP", ii.name().c_str());
		if (kkt_load_icon(data, len, ii.id(), w, h, name, first, last) == KKT_STATUS_OK)
			ret = true;
		else
			log_err("Ошибка загрузки пиктограммы %s в ККТ: 0x%.2hhx.", path, kkt_status);
	}
	return ret;
}

/* Запись сжатой пиктограммы в ККТ */
static bool write_icon_to_kkt_new(const IconInfo &ii)
{
	if (kkt == NULL)
		return false;
	bool ret = false;
	size_t len = 0, w = 0, h = 0;
	static char path[PATH_MAX];
	snprintf(path, ASIZE(path), ICONS_FOLDER "/%s.BMP", ii.name().c_str());
	const uint8_t *data = read_bmp(path, len, w, h, ICON_MIN_WIDTH, ICON_MAX_WIDTH,
		ICON_MIN_HEIGHT, ICON_MAX_HEIGHT);
	if (data != NULL){
		vector<uint8_t> cdata;
		if (compress_picture(data, len, w, h, cdata) && !cdata.empty()){
			char name[SPRN_MAX_ICON_NAME_LEN + 1];
			snprintf(name, sizeof(name), "%s.BMP", ii.name().c_str());
			if (kkt_load_icon_new(cdata.data(), cdata.size(), ii.id(), w, h, name) == KKT_STATUS_OK)
				ret = true;
			else
				log_err("Ошибка загрузки пиктограммы %s в ККТ: 0x%.2hhx.", path, kkt_status);
		}else
			log_err("Ошибка сжатия пиктограммы %s.", path);
	}
	return ret;
}

/* Обновление пиктограмм в ККТ "СПЕКТР-Ф" */
static bool update_icons_kkt(const list<IconInfo> &stored_icons)
{
	bool new_icons = kkt_has_param("SUPPORT_COMPRESSED_ICONS");	/* FIXME */
/* Сначала удаляем все пиктограммы из ККТ */
	set_term_state(st_kkt_icons);
	set_term_astate((intptr_t)"УДАЛЕНИЕ ВСЕХ ПИКТОГРАММ");
	if (kkt_erase_all_icons() != KKT_STATUS_OK){
		static char txt[MAX_TERM_ASTATE_LEN + 1];
		log_err("Ошибка удаления пиктограмм из ККТ: 0x%.2hhx.", kkt_status);
		snprintf(txt, sizeof(txt), "ОШИБКА УДАЛЕНИЯ %.2hhx", kkt_status);
		set_term_astate((intptr_t)txt);
		return false;
	}
/* Затем загружаем новые пиктограммы */
	size_t n = 1;
	kkt_begin_batch_mode();
	static char txt[MAX_TERM_ASTATE_LEN + 1];
	for (const auto &p : stored_icons){
		snprintf(txt, sizeof(txt), "%s (%zu из %zu)",
			p.name().c_str(), n, stored_icons.size());
		set_term_astate((intptr_t)txt);
		if (new_icons)
			write_icon_to_kkt_new(p);
		else
			write_icon_to_kkt(p, n == 1, n == stored_icons.size());
		n++;
	}
	kkt_end_batch_mode();
	return true;
}

/* Обновление пиктограмм в ККТ */
bool update_kkt_icons()
{
	if (kkt == NULL){
		log_err("ККТ не подключена.");
		return false;
	}
	fdo_suspend();
	bool ret = false;
	list<IconInfo> stored_icons, icons_to_load, icons_to_erase;
	find_stored_icons_kkt(stored_icons);
	check_kkt_icons(stored_icons, icons_to_load, icons_to_erase);
	if (!icons_to_load.empty() || !icons_to_erase.empty()){
		ret = update_icons_kkt(stored_icons);
		set_term_state(st_input);
	}else
		ret = true;
	fdo_resume();
	return ret;
}
