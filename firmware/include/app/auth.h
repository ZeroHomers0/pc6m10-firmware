/* 认证超时、挑战与重试接口。 */
#ifndef FIRMWARE_APP_AUTH_H
#define FIRMWARE_APP_AUTH_H

void auth_set_timeout(void);
void auth_challenge(void);
void auth_retry(void);

#endif /* FIRMWARE_APP_AUTH_H */
