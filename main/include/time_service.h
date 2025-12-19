#ifndef TIME_SERVICE_H
#define TIME_SERVICE_H

#include <time.h>
#include <stdbool.h>

void time_service_init(void);

/* true nếu hệ thống đã có thời gian hợp lệ */
bool time_service_get_time(struct tm *timeinfo);

#endif
