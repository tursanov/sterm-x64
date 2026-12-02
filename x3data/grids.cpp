/* Работа с разметками бланков БПУ/ККТ. (c) gsr 2015-2016, 2019, 2022, 2024, 2026 */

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
#include "x3data/grids.h"
#include "x3data/grids.hpp"
#include "x3data/icons.h"
#include "express.h"
#include "paths.h"
#include "sterm.h"
#include "termlog.h"
#include "transport.h"
#include "xbase64.h"

bool GridInfo::parse(const char *name)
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
	if ((sscanf(nm, "HU%d%4s%c", &nr, ext, &ch) == 2) && (strcmp(ext, bmp_ext) == 0)){
		if (isNrValid(nr)){
			_prefix = "HU";
			_date = 0;
			ret = true;
		}
	}else{
		int y, d;
		if (sscanf(nm, "%c%2d%2d%3d%4s%c", &pr, &nr, &y, &d, ext, &ch) == 5){
			pr = toupper(pr);
			if (((pr == 'L') || (pr == 'M')) && isNrValid(nr) &&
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
	}
	if (ret){
		_nr = nr;
		_id = nrToId(nr);
		_name.assign(nm, len - 4);
	}
	delete [] nm;
	return ret;
}

bool GridInfo::parse(const uint8_t *data, size_t len)
{
	if ((data == NULL) || (len == 0))
		return false;
	bool ret = false;
	int nr = 0;
	char nm[SPRN_MAX_GRID_NAME_LEN + 1];
	static const char old_prefix[] = "<HU";
	if (memcmp((const char *)data, old_prefix, ASIZE(old_prefix) - 1) == 0){
		bool tail = false;
		for (int i = ASIZE(old_prefix) - 1; i < 10; i++){
			uint8_t b = data[i];
			if (i < 9){
				if (tail){
					if (b != 0x20)
						break;
				}else if ((b >= 0x30) && (b <= 0x39)){
					nr *= 10;
					nr += b - 0x30;
				}else if (b == 0x20)
					tail = true;
				else
					break;
			}else if (b == '>'){
				if (isNrValid(nr)){
					snprintf(nm, ASIZE(nm), "HU%d", nr);
					_prefix = "HU";
					_date = 0;
					ret = true;
				}
			}
		}
	}else{
		char pr, ch;
		int y, d;
		if (sscanf((const char *)data, "<%c%2d%2d%3d%c", &pr, &nr, &y, &d, &ch) == 5){
			pr &= ~0x20;
			if (((pr == 'L') || (pr == 'M')) && (ch == '>') && isNrValid(nr) && (y > 14) && (d > 0) && (d < 367)){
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
	}
	if (ret){
		_nr = nr;
		_id = nrToId(nr);
		_name.assign(nm);
	}
	return ret;
}

/* Список разметок, полученный из "Экспресс" */
static list<GridInfo> x3_grids_sprn;
static list<GridInfo> x3_grids_kkt;

bool has_x3_grids()
{
	return !x3_grids_sprn.empty() || !x3_grids_kkt.empty();
}

void clr_x3_grids()
{
	x3_grids_kkt.clear();
	x3_grids_sprn.clear();
}

static list<GridInfo> grids_to_create_sprn;
static list<GridInfo>::const_iterator grids_to_create_sprn_ptr = grids_to_create_sprn.cbegin();

static list<GridInfo> grids_to_create_kkt;
static list<GridInfo>::const_iterator grids_to_create_kkt_ptr = grids_to_create_kkt.cbegin();

static inline void clr_grid_lst_sprn()
{
	grids_to_create_sprn.clear();
	grids_to_create_sprn_ptr = grids_to_create_sprn.cbegin();
}

static inline void clr_grid_lst_kkt()
{
	grids_to_create_kkt.clear();
	grids_to_create_kkt_ptr = grids_to_create_kkt.cbegin();
}

static inline void clr_grid_lists()
{
	clr_grid_lst_sprn();
	clr_grid_lst_kkt();
}

bool need_grids_sync_sprn()
{
	return !grids_to_create_sprn.empty();
}

bool need_grids_sync_kkt()
{
	return !grids_to_create_kkt.empty();
}

static regex_t reg;

static int grid_selector(const struct dirent *entry)
{
	return regexec(&reg, entry->d_name, 0, NULL, 0) == REG_NOERROR;
}

/* Поиск на диске разметок бланков по регулярному выражению */
static bool find_stored_grids(list<GridInfo> &stored_grids, const char *pattern)
{
	if (pattern == NULL)
		return false;
	else if (!create_folder_if_need(GRIDS_FOLDER)){
		log_err("Каталог " GRIDS_FOLDER " не существует и не может быть создан.");
		return false;
	}
	int rc = regcomp(&reg, pattern, REG_EXTENDED | REG_NOSUB);
	if (rc != REG_NOERROR){
		log_err("Ошибка компиляции регулярного выражения для '%s': %d.", pattern, rc);
		return false;
	}
	struct dirent **names;
	int n = scandir(GRIDS_FOLDER, &names, grid_selector, alphasort);
	if (n == -1){
		log_sys_err("Ошибка поиска разметок бланков в каталоге " GRIDS_FOLDER ":");
		regfree(&reg);
		return false;
	}
	bool ret = false;
	for (int i = 0; i < n; i++){
		static char path[PATH_MAX];
		snprintf(path, ASIZE(path), GRIDS_FOLDER "/%s", names[i]->d_name);
		GridInfo gi;
		if (gi.parse(names[i]->d_name)){
			stored_grids.push_back(gi);
			ret = true;
		}
	}
	free(names);
	regfree(&reg);
	return ret;
}

/* Поиск на диске разметок бланков для БПУ */
static bool find_stored_grids_sprn(list<GridInfo> &stored_grids)
{
	stored_grids.clear();
	find_stored_grids(stored_grids, "^HU[1-9].[Bb][Mm][Pp]$");
	find_stored_grids(stored_grids, "^L[0-9]{7}\\.[Bb][Mm][Pp]$");
	return !stored_grids.empty();
}

/* Поиск на диске разметок бланков для ККТ */
static bool find_stored_grids_kkt(list<GridInfo> &stored_grids)
{
	stored_grids.clear();
	find_stored_grids(stored_grids, "^M[0-9]{7}\\.[Bb][Mm][Pp]$");
	return !stored_grids.empty();
}

/*
 * Создание списков разметок бланков для закачки/удаления на основании списка
 * из "Экспресс" и файлов на диске.
 */
static void check_stored_grids(const list<GridInfo> &x3_grids, list<GridInfo> &grids_to_create,
	bool (*find_fn)(list<GridInfo> &))
{
	grids_to_create.clear();
/* Создаём список разметок бланков, хранящихся в терминале */
	list<GridInfo> stored_grids;
	find_fn(stored_grids);
/* Ищем разметки бланков для закачки */
	for (const auto &p : x3_grids){
		bool found = false;
		for (const auto &p1 : stored_grids){
			if (p1.id() != p.id())
				;
			else if (p.isSameDate(p1)){
				found = true;
				break;
			}
		}
		if (!found)
			grids_to_create.push_back(p);
	}
}

/* Создание списка разметок бланков для БПУ */
static inline void check_stored_grids_sprn(const list<GridInfo> &x3_grids)
{
	check_stored_grids(x3_grids, grids_to_create_sprn, find_stored_grids_sprn);
}

/* Создание списка разметок бланков для ККТ */
static inline void check_stored_grids_kkt(const list<GridInfo> &x3_grids)
{
	check_stored_grids(x3_grids, grids_to_create_kkt, find_stored_grids_kkt);
}

/* Поиск в абзаце ответа идентификаторов разметок бланков для БПУ/ККТ */
static bool check_x3_grids(const uint8_t *data, size_t len, list<GridInfo> &x3_grids_sprn,
	list<GridInfo> &x3_grids_kkt)
{
	if ((data == NULL) || (len == 0))
		return false;
	x3_grids_sprn.clear();
	x3_grids_kkt.clear();
	for (size_t i = 0; (data[i] == 0x3c) && ((i + 1) < len); i++){
		const uint8_t *p = (const uint8_t *)memchr(data + i + 1, 0x3e, len - i - 1);
		if (p == NULL)
			break;
		GridInfo gi;
		if (gi.parse(data + i, len - 1)){
			if ((gi.prefix() == "HU") || (gi.prefix() == "L"))
				x3_grids_sprn.push_back(gi);
			else if (gi.prefix() == "M")
				x3_grids_kkt.push_back(gi);
		}
		i += p - (data + i);
	}
	return !x3_grids_sprn.empty() || !x3_grids_kkt.empty();
}

bool check_x3_grids(const uint8_t *data, size_t len)
{
	bool ret = check_x3_grids(data, len, x3_grids_sprn, x3_grids_kkt);
	if (ret){
		check_stored_grids_sprn(x3_grids_sprn);
		check_stored_grids_kkt(x3_grids_kkt);
	}
	return ret;
}

/* Максимальный размер буфера сжатой разметки бланка */
static const size_t MAX_COMPRESSED_GRID_LEN = 65536;
/* Буфер для приёма сжатой разметки бланка */
static uint8_t grid_buf[MAX_COMPRESSED_GRID_LEN];
/* Текущий размер принятых данных сжатой разметки бланка */
static size_t grid_buf_idx = 0;
/* Максимальный размер данных изображения */
static const size_t MAX_BMP_DATA_LEN = 524288;		/* 512K */

/* Автозапрос для получения разметки бланка по частям */
static uint8_t grid_auto_req[REQ_BUF_LEN];
/* Длина автозапроса */
static size_t grid_auto_req_len = 0;

/* Минимальная ширина разметки бланка в мм */
#define GRID_MIN_WIDTH		1
/* Максимальная ширина разметки бланка в мм */
#define GRID_MAX_WIDTH		204
/* Минимальная высота разметки бланка в мм */
#define GRID_MIN_HEIGHT		1
/* Максимальная высота разметки бланка в мм */
#define GRID_MAX_HEIGHT		82

/* Проверка заголовка разметки бланка */
static bool check_grid_header(const struct pic_header *hdr, uint8_t id)
{
	bool ret = false;
	if (hdr == NULL)
		log_err("hdr = NULL");
	else if (hdr->hdr_len != sizeof(*hdr))
		log_err("Несоответствие длины разметки бланка.");
	else if (hdr->id != id)
		log_err("Несоответствие идентификатора разметки бланка.");
	else if ((hdr->w < GRID_MIN_WIDTH) || (hdr->w > GRID_MAX_WIDTH))
		log_err("Неправильная ширина разметки бланка.");
	else if ((hdr->h < GRID_MIN_HEIGHT) || (hdr->h > GRID_MAX_HEIGHT))
		log_err("Неправильная высота разметки бланка.");
	else if (!GridInfo::isIdValid(hdr->id) || (hdr->id == 0x38))
		log_err("Неправильный идентификатор разметки бланка.");
	else if ((hdr->data_len == 0) || (hdr->data_len > MAX_COMPRESSED_GRID_LEN))
		log_err("Неправильная длина данных разметки бланка.");
	else{
		ret = true;
		for (size_t i = 0; i < sizeof(hdr->name); i++){
			char ch = hdr->name[i];
			if (ch == 0)
				break;
			else if (ch < 0x20){
				log_err("Неправильное имя разметки бланка.");
				ret = false;
				break;
			}
		}
	}
	return ret;
}

/* Отправка начального запроса на получение разметки бланка */
static void send_grid_request(const GridInfo &grid)
{
	int offs = get_req_offset();
	req_len = offs;
	req_len += snprintf((char *)req_buf + req_len, ASIZE(req_buf) - req_len,
		"P55TR(EXP.DATA.MAKET   %-8s)000000000", grid.name().c_str());
	set_scr_request(req_buf + offs, req_len - offs, true);
	wrap_text();
}

/* Отправка автозапроса для получения разметки бланка */
static void send_grid_auto_request()
{
	req_len = get_req_offset();
	memcpy(req_buf + req_len, grid_auto_req, grid_auto_req_len);	/* FIXME */
	set_scr_request(grid_auto_req, grid_auto_req_len, true);
	req_len += grid_auto_req_len;
	wrap_text();
}

/* Декодирование разметки бланка, распаковка и сохранение в файле на диске */
static bool store_grid(const GridInfo &gi)
{
	if (grid_buf_idx == 0){
		log_err("Буфер данных пуст.");
		return false;
	}
	size_t len = 0;
	if (!xbase64_decode(grid_buf, grid_buf_idx, grid_buf, grid_buf_idx, &len) || (len == 0)){
		log_err("Ошибка декодирования данных.");
		return false;
	}
	BITMAPFILEHEADER bmp_hdr;
	size_t l = sizeof(bmp_hdr);
	int rc = uncompress((uint8_t *)&bmp_hdr, &l, grid_buf, len);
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
	rc = uncompress(bmp_data.get(), &bmp_len, grid_buf, len);
	if (rc != Z_OK){
		log_err("Ошибка распаковки BMP (%d).", rc);
		return false;
	}
	char path[PATH_MAX];
	snprintf(path, ASIZE(path), GRIDS_FOLDER "/%s.BMP", gi.name().c_str());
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

/* Вызывается после получения ответа на запрос разметки бланка БПУ/ККТ */
void on_response_grid(void)
{
	grid_auto_req_len = 0;
	static char err_msg[1024];
	err_msg[0] = 0;
/* 0 -- данные разметки бланка; 1 -- другой ответ, обработка не требуется; 2 -- другой ответ, требуется обработка */
	int non_grid_resp = 0;
	set_term_state(st_resp);
	int grid_para = -1, req_para = -1;
	size_t grid_len = 0, req_len = 0;
	if (find_pic_data(&grid_para, &req_para) && (grid_para != -1)){
		grid_len = handle_para(grid_para);
		if (grid_len > (ASIZE(grid_buf) - grid_buf_idx)){
			snprintf(err_msg, ASIZE(err_msg), "Переполнение буфера данных разметки бланка.");
			non_grid_resp = 1;
		}else if (grid_len > 0){
			memcpy(grid_buf + grid_buf_idx, text_buf, grid_len);
			grid_buf_idx += grid_len;
			if (req_para != -1){
				req_len = handle_para(req_para);
				if (req_len > 0){
					memcpy(grid_auto_req, text_buf, req_len);
					grid_auto_req_len = req_len;
					send_grid_auto_request();
				}
			}else if (req_type == req_grid_sprn){
				store_grid(*grids_to_create_sprn_ptr++);
				grid_buf_idx = 0;
				if (grids_to_create_sprn_ptr == grids_to_create_sprn.cend()){
					x3data_sync_ok |= X3_SYNC_SPRN_GRIDS;
					sync_grids_kkt();
				}else
					send_grid_request(*grids_to_create_sprn_ptr);
			}else if (req_type == req_grid_kkt){
				store_grid(*grids_to_create_kkt_ptr++);
				grid_buf_idx = 0;
				if (grids_to_create_kkt_ptr == grids_to_create_kkt.cend()){
					x3data_sync_ok |= X3_SYNC_KKT_GRIDS;
					sync_icons_sprn();
				}else
					send_grid_request(*grids_to_create_kkt_ptr);
			}
		}else{
			snprintf(err_msg, ASIZE(err_msg), "Получены данные разметки бланка нулевой длины.");
			non_grid_resp = 1;
		}
	}else{
		snprintf(err_msg, ASIZE(err_msg), "Не найдены данные разметки бланка.");
		non_grid_resp = 2;
	}
	if ((err_msg[0] != 0) || (non_grid_resp != 0)){
		if (req_type == req_grid_sprn)
			x3data_sync_fail |= X3_SYNC_SPRN_GRIDS;
		else if (req_type == req_grid_kkt)
			x3data_sync_fail |= X3_SYNC_KKT_GRIDS;
	}
	if (err_msg[0] != 0){
		log_err(err_msg);
		grid_buf_idx = 0;
	}
	if (non_grid_resp != 0){
		req_type = req_regular;
		x3data_sync_report_dlg();
		if (non_grid_resp == 2)
			execute_resp();
	}
}

/* Удаление разметки бланка с диска */
static bool remove_grid(const GridInfo &gi)
{
	static char path[PATH_MAX];
	snprintf(path, ASIZE(path), GRIDS_FOLDER "/%s.BMP", gi.name().c_str());
	bool ret = unlink(path) == 0;
	if (ret)
		log_dbg("Разметка бланка %s удалена.", path);
	else
		log_sys_err("Ошибка удаления разметки бланка %s:", path);
	return ret;
}

/* Удаление разметок бланков с диска */
template <typename container>
static int remove_grids(const container &grids_to_remove)
{
	int ret = 0;
	for (const auto &p : grids_to_remove){
		if (remove_grid(p))
			ret++;
	}
	return ret;
}

/* Начало синхронизации разметок бланков с "Экспресс" */
static bool sync_grids(list<GridInfo> &grids_to_create)
{
	if (need_grids_sync() && !grids_to_create.empty())
		send_grid_request(grids_to_create.front());
	return true;
}

bool sync_grids_sprn()
{
	bool ret = true;
	if (need_grids_sync_sprn()){
		req_type = req_grid_sprn;
		grids_to_create_sprn_ptr = grids_to_create_sprn.cbegin();
		ret = sync_grids(grids_to_create_sprn);
	}else
		ret = sync_grids_kkt();
	return ret;
}

bool sync_grids_kkt()
{
	bool ret = true;
	if (need_grids_sync_kkt()){
		req_type = req_grid_kkt;
		grids_to_create_kkt_ptr = grids_to_create_kkt.cbegin();
		ret = sync_grids(grids_to_create_kkt);
	}else
		ret = sync_icons_sprn();
	return ret;
}

/* Удаление ненужных разметок */
static int adjust_stored_grids(const list<GridInfo> &x3_grids, bool (*find_fn)(list<GridInfo> &))
{
	log_dbg("%d x3_grids.", x3_grids.size());
	int ret = 0;
	list<GridInfo> stored_grids;
	find_fn(stored_grids);
	std::map<uint8_t, vector<GridInfo>> grids;
/* Создаём список разметок на диске с учётом повторяющихся идентификаторов */
	for (const auto &p : stored_grids){
		uint8_t id = p.id();
		auto pp = grids.find(id);
		if (pp == grids.end())
			grids[id].push_back(p);
		else
			pp->second.push_back(p);
	}
/* Сортируем списки разметок для каждого идентификатора по убыванию даты */
	for (auto &p : grids){
		if (p.second.size() > 1)
			sort(p.second.begin(), p.second.end(), [](const auto &a, const auto &b){
				return a.isNewer(b);
				});
	}
/* Удаляем ненужные элементы */
	for (auto &p : grids){
		auto &v = p.second;
		auto px3 = find_if(x3_grids.begin(), x3_grids.end(), [p](const auto &gi){
			return gi.id() == p.first;});
		if (px3 == x3_grids.end())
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
			ret += remove_grids(v);
	}
	return ret;
}

static inline int adjust_stored_grids_sprn()
{
	return adjust_stored_grids(x3_grids_sprn, find_stored_grids_sprn);
}

static inline int adjust_stored_grids_kkt()
{
	return adjust_stored_grids(x3_grids_kkt, find_stored_grids_kkt);
}

int adjust_stored_grids()
{
	int ret = 0;
	ret += adjust_stored_grids_sprn();
	ret += adjust_stored_grids_kkt();
	return ret;
}

/* Получение списка разметок бланков из БПУ */
static bool find_sprn_grids(list<GridInfo> &sprn_grids)
{
	bool ret = false;
	sprn_grids.clear();
	int sprn_type = sprn_get_type();
	if (sprn_type == SPRN_SPECTRUM){
		static struct pic_header grids[SPRN_MAX_GRIDS];
		size_t len = sizeof(grids);
		if (sprn_get_grid_lst((uint8_t *)grids, &len) == SPRN_RET_OK){
			size_t n = len / sizeof(*grids);
			for (int i = 0; i < n; i++){
				struct pic_header *hdr = grids + i;
				char name[SPRN_MAX_GRID_NAME_LEN + 1];
				strncpy(name, (const char *)hdr->name, SPRN_MAX_GRID_NAME_LEN);
				name[SPRN_MAX_GRID_NAME_LEN] = 0;
				GridInfo gi;
				if (gi.parse(name))
					sprn_grids.push_back(gi);
			}
			ret = true;
		}else
			log_err("Ошибка получения разметок бланков из БПУ.");
	}else if (sprn_type == SPRN_VIDEOTON){
		static char names[SPRN_MAX_PICS * (SPRN_MAX_PIC_NAME_LEN + 1)];
		size_t len = sizeof(names);
		if (sprn_get_grid_lst((uint8_t *)names, &len) == SPRN_RET_OK){
			const char *name = names;
			for (int i = 0; (len > 0) && (i < SPRN_MAX_PICS); i++){
				GridInfo gi;
				if (gi.parse(name))
					sprn_grids.push_back(gi);
				size_t l = strlen(name) + 1;
				name += l;
				if (l > len)
					len = 0;
				else
					len -= l;
			}
			ret = true;
		}else
			log_err("Ошибка получения разметок бланков из БПУ.");
	}else
		log_err("Неизвестный тип БПУ: %d.", sprn_type);
	if (ret)
		log_dbg("Количество разметок бланков в БПУ: %zu.", sprn_grids.size());
	return ret;
}

/* Создание списка разметок бланков БПУ для загрузки и удаления */
static void check_sprn_grids(const list<GridInfo> &stored_grids, list<GridInfo> &grids_to_load,
	list<GridInfo> &grids_to_erase)
{
	grids_to_load.clear();
	grids_to_erase.clear();
/* Создаём список разметок бланков в БПУ */
	list<GridInfo> sprn_grids;
	if (!find_sprn_grids(sprn_grids))
		return;
/* Ищем разметки бланков для загрузки */
	for (const auto &p : stored_grids){
		auto p1 = find_if(sprn_grids.cbegin(), sprn_grids.cend(),
			[p](const GridInfo &gi) {return gi.id() == p.id();});
		if (p1 == sprn_grids.end())
			grids_to_load.push_back(p);
		else if (p.isNewer(*p1)){
			grids_to_load.push_back(p);
			grids_to_erase.push_back(*p1);
		}
	}
/* Ищем разметки бланков для удаления */
	for (const auto &p : sprn_grids){
		if (find_if(stored_grids.cbegin(), stored_grids.cend(),
				[p](const GridInfo &gi) {return gi.id() == p.id();}) == stored_grids.cend())
			grids_to_erase.push_back(p);
	}
	log_dbg("Количество разметок для загрузки: %zu; для удаления: %zu.",
		grids_to_load.size(), grids_to_erase.size());
	if (!grids_to_load.empty()){
		log_dbg("Разметки для загрузки:");
		for (const auto &p : grids_to_load)
			log_dbg("> %.2hhu (0x%.2hhx): %s.", p.nr(), p.id(), p.name().c_str());
	}
	if (!grids_to_erase.empty()){
		log_dbg("Разметки для удаления:");
		for (const auto &p : grids_to_erase)
			log_dbg("X %.2hhu (0x%.2hhx): %s.", p.nr(), p.id(), p.name().c_str());
	}
}

/* Запись заданной разметки бланка в БПУ */
static bool write_grid_to_sprn(const GridInfo &gi)
{
	int sprn_type = sprn_get_type();
	if (sprn_type == SPRN_UNKNOWN)
		return false;
	bool ret = false;
	size_t len = 0, w = 0, h = 0;
	static char path[PATH_MAX];
	snprintf(path, ASIZE(path), GRIDS_FOLDER "/%s.BMP", gi.name().c_str());
	const uint8_t *data = read_bmp(path, len, w, h, GRID_MIN_WIDTH, GRID_MAX_WIDTH,
		GRID_MIN_HEIGHT, GRID_MAX_HEIGHT);
	if (data != NULL){
		char name[SPRN_MAX_GRID_NAME_LEN + 1];
		snprintf(name, sizeof(name), "%s.BMP", gi.name().c_str());
		if (sprn_type == SPRN_SPECTRUM){
			vector<uint8_t> cdata;
			if (compress_picture(data, len, w, h, cdata) && !cdata.empty()){
				if (load_grid_sprn(cdata.data(), cdata.size(), gi.id(),
						w, h, name) == SPRN_RET_OK)
					ret = true;
				else
					log_err("Ошибка загрузки разметки бланка %s в БПУ.", path);
			}else
				log_err("Ошибка сжатия разметки бланка %s.", path);
		}else if (sprn_type == SPRN_VIDEOTON){
			if (load_pic_vtsv(data, len, gi.nr(), w, h, name) == SPRN_RET_OK)
				ret = true;
			else
				log_err("Ошибка загрузки разметки бланка %s в БПУ.", path);
		}else
			log_err("Неизвестный тип БПУ: %d.", sprn_type);
	}
	return ret;
}

/* Удаление заданной разметки бланка из БПУ */
static bool erase_grid_from_sprn(const GridInfo &gi)
{
	int sprn_type = sprn_get_type();
	if (sprn_type == SPRN_UNKNOWN)
		return false;
	bool ret = false;
	if (sprn_type == SPRN_SPECTRUM){
		if (erase_grid_sprn(gi.id()) == SPRN_RET_OK){
			log_dbg("Разметка бланка 0x%.2hhx удалена из БПУ \"СПЕКТР-ДС\".", gi.id());
			ret = true;
		}else
			log_err("Ошибка удаления разметки бланка 0x%.2hhx из БПУ \"СПЕКТР-ДС\".",
				gi.id());
	}else if (sprn_type == SPRN_VIDEOTON){
		if (erase_pic_vtsv(gi.nr()) == SPRN_RET_OK){
			log_dbg("Разметка бланка %hhu удалена из БПУ \"Видеотон\".", gi.nr());
			ret = true;
		}else
			log_err("Ошибка удаления разметки бланка %hhu из БПУ \"Видеотон\".", gi.nr());
	}else
		log_err("Неизвестный тип БПУ: %d.", sprn_type);
	return ret;
}

/* Обновление разметок бланков в БПУ "Видеотон" */
static bool update_grids_vtsv(const list<GridInfo> &grids_to_erase,
	const list<GridInfo> &grids_to_load)
{
	static char txt[MAX_TERM_ASTATE_LEN + 1];
	size_t n = 1;
/* Сначала удаляем ненужные разметки бланков из БПУ */
	set_term_state(st_sprn_grids);
	for (const auto &p : grids_to_erase){
		snprintf(txt, sizeof(txt), "УДАЛЕНИЕ %s (%zu из %zu)", p.name().c_str(), n++,
			grids_to_erase.size());
		set_term_astate((intptr_t)txt);
		erase_grid_from_sprn(p);
	}
/* Затем загружаем новые разметки бланков в БПУ */
	n = 1;
	for (const auto &p : grids_to_load){
		snprintf(txt, sizeof(txt), "%s (%zu из %zu)", p.name().c_str(), n++,
			grids_to_load.size());
		set_term_astate((intptr_t)txt);
		write_grid_to_sprn(p);
	}
	return true;
}

/* Обновление разметок бланков в БПУ "СПЕКТР-ДС" */
static bool update_grids_sprn(const list<GridInfo> &stored_grids)
{
	static char txt[MAX_TERM_ASTATE_LEN + 1];
/* Сначала удаляем все разметки бланков из БПУ */
	set_term_state(st_sprn_grids);
	set_term_astate((intptr_t)"УДАЛЕНИЕ ВСЕХ РАЗМЕТОК");
	if (erase_grid_all_sprn() != SPRN_RET_OK){
		log_err("Ошибка удаления разметок бланков из БПУ \"СПЕКТР-ДС\".");
		snprintf(txt, sizeof(txt), "ОШИБКА УДАЛЕНИЯ");
		set_term_astate((intptr_t)txt);
		return false;
	}
/* Затем загружаем новые разметки бланков */
	size_t n = 1;
	for (const auto &p : stored_grids){
		snprintf(txt, sizeof(txt), "%s (%zu из %zu)", p.name().c_str(), n++,
			stored_grids.size());
		set_term_astate((intptr_t)txt);
		write_grid_to_sprn(p);
	}
	return true;
}

/* Обновление разметок бланков в БПУ */
bool update_sprn_grids(void)
{
	int sprn_type = sprn_get_type();
	log_dbg("sprn_type = %d.", sprn_type);
	if (sprn_type == SPRN_UNKNOWN){
		log_err("БПУ отсутствует.");
		return false;
	}
	bool ret = false;
	list<GridInfo> stored_grids, grids_to_load, grids_to_erase;
	find_stored_grids_sprn(stored_grids);
	check_sprn_grids(stored_grids, grids_to_load, grids_to_erase);
	if (!grids_to_load.empty() || !grids_to_erase.empty()){
		if (sprn_type == SPRN_SPECTRUM)
			ret = update_grids_sprn(stored_grids);
		else if (sprn_type == SPRN_VIDEOTON)
			ret = update_grids_vtsv(grids_to_erase, grids_to_load); 
		else
			log_err("Неизвестный тип БПУ: %d.", sprn_type);
	}else
		ret = true;
	set_term_state(st_input);
	return ret;
}

/* Получение списка разметок бланков из ККТ */
static bool find_kkt_grids(list<GridInfo> &kkt_grids)
{
	bool ret = false;
	kkt_grids.clear();
	size_t len = sizeof(grid_buf);
	uint8_t status = kkt_get_grid_lst(grid_buf, &len);
	if (status == KKT_STATUS_OK){
		size_t n = grid_buf[0];
		const struct pic_header *hdr = (const struct pic_header *)(grid_buf + 1);
		for (size_t i = 0; i < n; i++, hdr++){
			if (check_grid_header(hdr, hdr->id)){
				char name[SPRN_MAX_GRID_NAME_LEN + 1];
				memcpy(name, hdr->name, sizeof(hdr->name));
				name[SPRN_MAX_GRID_NAME_LEN] = 0;
				GridInfo gi;
				if (gi.parse(name))
					kkt_grids.push_back(gi);
				else
					log_err("Ошибка разбора.");
			}
		}
		ret = true;
	}else
		log_err("Ошибка получения списка разметок бланков из ККТ: 0x%.2hhx (%s).",
			status, kkt_status_str(status));
	return ret;
}

/* Создание списка разметок бланков ККТ для загрузки и удаления */
static void check_kkt_grids(const list<GridInfo> &stored_grids, list<GridInfo> &grids_to_load,
	list<GridInfo> &grids_to_erase)
{
	grids_to_load.clear();
	grids_to_erase.clear();
/* Создаём список разметок бланков в ККТ */
	list<GridInfo> kkt_grids;
	if (!find_kkt_grids(kkt_grids))
		return;
/* Ищем разметки бланков для загрузки */
	for (const auto &p : stored_grids){
		auto p1 = find_if(kkt_grids.cbegin(), kkt_grids.cend(),
			[p](const GridInfo &gi) {return gi.id() == p.id();});
		if (p1 == kkt_grids.end())
			grids_to_load.push_back(p);
		else if (p.isNewer(*p1)){
			grids_to_load.push_back(p);
			grids_to_erase.push_back(*p1);
		}
	}
/* Ищем разметки бланков для удаления */
	for (const auto &p : kkt_grids){
		if (find_if(stored_grids.cbegin(), stored_grids.cend(),
				[p](const GridInfo &gi) {return gi.id() == p.id();}) == stored_grids.cend())
			grids_to_erase.push_back(p);
	}
}

/* Запись заданной разметки бланка в ККТ */
static bool write_grid_to_kkt(const GridInfo &gi)
{
	if (kkt == NULL)
		return false;
	bool ret = false;
	size_t len = 0, w = 0, h = 0;
	static char path[PATH_MAX];
	snprintf(path, ASIZE(path), GRIDS_FOLDER "/%s.BMP", gi.name().c_str());
	const uint8_t *data = read_bmp(path, len, w, h, GRID_MIN_WIDTH, GRID_MAX_WIDTH,
		GRID_MIN_HEIGHT, GRID_MAX_HEIGHT);
	if (data != NULL){
		vector<uint8_t> cdata;
		if (compress_picture(data, len, w, h, cdata) && !cdata.empty()){
			char name[SPRN_MAX_GRID_NAME_LEN + 1];
			snprintf(name, sizeof(name), "%s.BMP", gi.name().c_str());
			if (kkt_load_grid(cdata.data(), cdata.size(), gi.id(), w, h, name) == KKT_STATUS_OK)
				ret = true;
			else
				log_err("Ошибка загрузки разметки бланка %s в ККТ: 0x%.2hhx.", path, kkt_status);
		}else
			log_err("Ошибка сжатия разметки бланка %s.", path);
	}
	return ret;
}

/* Обновление разметок бланков в ККТ "СПЕКТР-Ф" */
static bool update_grids_kkt(const list<GridInfo> &stored_grids)
{
	static char txt[MAX_TERM_ASTATE_LEN + 1];
/* Сначала удаляем все разметки бланков из ККТ */
	set_term_state(st_kkt_grids);
	set_term_astate((intptr_t)"УДАЛЕНИЕ ВСЕХ РАЗМЕТОК");
	if (kkt_erase_all_grids() != KKT_STATUS_OK){
		log_err("Ошибка удаления разметок бланков из ККТ: 0x%.2hhx.", kkt_status);
		snprintf(txt, sizeof(txt), "ОШИБКА УДАЛЕНИЯ %.2hhx", kkt_status);
		set_term_astate((intptr_t)txt);
		return false;
	}
/* Затем загружаем новые разметки бланков */
	size_t n = 1;
	kkt_begin_batch_mode();
	for (const auto &p : stored_grids){
		snprintf(txt, sizeof(txt), "%s (%zu из %zu)",
			p.name().c_str(), n++, stored_grids.size());
		set_term_astate((intptr_t)txt);
		write_grid_to_kkt(p);
	}
	kkt_end_batch_mode();
	return true;
}

/* Обновление разметок бланков в ККТ */
bool update_kkt_grids()
{
	if (kkt == NULL){
		log_err("ККТ не подключена.");
		return false;
	}
	fdo_suspend();
	bool ret = false;
	list<GridInfo> stored_grids, grids_to_load, grids_to_erase;
	find_stored_grids_kkt(stored_grids);
	check_kkt_grids(stored_grids, grids_to_load, grids_to_erase);
	if (!grids_to_load.empty() || !grids_to_erase.empty()){
		ret = update_grids_kkt(stored_grids);
		set_term_state(st_input);
	}else
		ret = true;
	fdo_resume();
	return ret;
}
