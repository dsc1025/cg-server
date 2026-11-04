#ifndef CG_ACCOUNT_PASSWORD_H
#define CG_ACCOUNT_PASSWORD_H

int cg_account_password_hash(const char *password, const char *cdkey, char output[37]);

#endif
