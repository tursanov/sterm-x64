/* Интерфейс для работы с разметками бланков для C. (c) gsr 2024 */

#if !defined X3DATA_GRIDS_H
#define X3DATA_GRIDS_H

#include "x3data/common.h"

__BEGIN_DECLS

extern bool check_x3_grids(const uint8_t *data, size_t len);
extern bool has_x3_grids(void);
extern void clr_x3_grids(void);
extern bool need_grids_sync_sprn(void);
extern bool need_grids_sync_kkt(void);
static inline bool need_grids_sync(void)
{
	return need_grids_sync_sprn() || need_grids_sync_kkt();
}
extern bool sync_grids_sprn(void);
extern bool sync_grids_kkt(void);
extern void on_response_grid(void);

/* Удаление ненужных разметок бланков с диска */
extern int adjust_stored_grids(void);

/* Обновление разметок бланков в БПУ */
extern bool update_sprn_grids(void);
/* Обновление разметок бланков в ККТ */
extern bool update_kkt_grids(void);

__END_DECLS

#endif		/* X3DATA_GRIDS_H */
