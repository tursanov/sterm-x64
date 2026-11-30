/* Интерфейс для работы с пиктограммами для C. (c) gsr 2024 */

#if !defined X3DATA_ICONS_H
#define X3DATA_ICONS_H

#include "x3data/common.h"

__BEGIN_DECLS

extern bool check_x3_icons(const uint8_t *data, size_t len);
extern bool has_x3_icons(void);
extern void clr_x3_icons(void);
extern bool need_icons_sync_sprn(void);
extern bool need_icons_sync_kkt(void);
static inline bool need_icons_sync(void)
{
	return need_icons_sync_sprn() || need_icons_sync_kkt();
}
extern bool sync_icons_sprn(void);
extern bool sync_icons_kkt(void);
extern void on_response_icon(void);

/* Удаление ненужных пиктограмм с диска */
extern int adjust_stored_icons(void);

/* Обновление пиктограмм в БПУ */
extern bool update_sprn_icons(void);
/* Обновление пиктограмм в ККТ */
extern bool update_kkt_icons(void);

__END_DECLS

#endif		/* X3DATA_ICONS_H */
