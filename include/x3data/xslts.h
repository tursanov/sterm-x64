/* Интерфейс для работы с таблицами XSLT для C. (c) gsr 2024 */

#if !defined X3DATA_XSLTS_H
#define X3DATA_XSLTS_H

#include "x3data/common.h"

__BEGIN_DECLS

extern bool check_x3_xslt(const uint8_t *data, size_t len);
extern bool has_x3_xslt(void);
extern void clr_x3_xslt(void);
extern bool need_xslt_sync(void);
extern bool sync_xslt(void);
extern void on_response_xslt(void);

/* Удаление ненужных таблиц XSLT с диска */
extern int adjust_stored_xslt(void);

__END_DECLS

#endif		/* X3DATA_XSLTS_H */
