package storage

import (
	"context"
	"crypto/md5"
	"crypto/subtle"
	"database/sql"
	"errors"
	"fmt"
	"strings"
)

var ErrRejected = errors.New("account rejected")
var ErrIPLimit = errors.New("IP limit reached")
var ErrConflict = errors.New("unexpected owner or row count")

type accountRow struct {
	key                string
	account, password  sql.NullString
	enabled, used, bad int32
}

func accountName(v string) (string, error) {
	b := []byte(v)
	for i, c := range b {
		switch {
		case c < 32 || c >= 128:
			return "", ErrRejected
		case c == '%' || c == 92:
			b[i] = '/'
		case c == 39 || c == '"':
			b[i] = 96
		}
	}
	return string(b), nil
}
func accountDigest(name, password string) string {
	return fmt.Sprintf("md5:%x", md5.Sum([]byte(password+"_cgmsv_"+strings.ToLower(name))))
}
func (a accountRow) verify(name, password string) (string, error) {
	if a.enabled != 1 {
		return "", ErrRejected
	}
	if a.used != 1 {
		return "", nil
	}
	if name == "" || a.key != name || a.account.String != name {
		return "", ErrRejected
	}
	// Only for existing legacy records; do not expose either representation in logs.
	digest := accountDigest(name, password)
	if strings.HasPrefix(a.password.String, "md5:") {
		if subtle.ConstantTimeCompare([]byte(a.password.String), []byte(digest)) != 1 {
			return "", ErrRejected
		}
		return "", nil
	}
	if !a.password.Valid || subtle.ConstantTimeCompare([]byte(a.password.String), []byte(password)) != 1 {
		return "", ErrRejected
	}
	return digest, nil
}
func (s *Store) Authenticate(ctx context.Context, account, password, ip string, limit int32) (int32, error) {
	name, err := accountName(account)
	if err != nil {
		return 0, err
	}
	var a accountRow
	err = s.transaction(ctx, func(tx *sql.Tx) error {
		if limit != 0 {
			var count int32
			if e := tx.QueryRowContext(ctx, "SELECT COUNT(*) FROM tbl_lock2 WHERE IP=?", ip).Scan(&count); e != nil {
				return e
			}
			if count < 0 || count >= limit {
				return ErrIPLimit
			}
		}
		rows, e := tx.QueryContext(ctx, "SELECT CdKey,AccountID,AccountPassWord,EnableFlg,UseFlg,BadMsg FROM tbl_user WHERE AccountID=? LIMIT 2 FOR UPDATE", name)
		if e != nil {
			return e
		}
		defer rows.Close()
		if !rows.Next() {
			if rows.Err() != nil {
				return rows.Err()
			}
			return ErrRejected
		}
		if e = rows.Scan(&a.key, &a.account, &a.password, &a.enabled, &a.used, &a.bad); e != nil {
			return e
		}
		if rows.Next() {
			return ErrRejected
		}
		if e = rows.Err(); e != nil {
			return e
		}
		digest, e := a.verify(name, password)
		if e != nil || digest == "" {
			return e
		}
		return one(ctx, tx, "UPDATE tbl_user SET AccountPassWord=? WHERE CdKey=?", digest, name)
	})
	if err != nil {
		return 0, err
	}
	return a.bad, nil
}
func one(ctx context.Context, tx *sql.Tx, q string, args ...any) error {
	r, e := tx.ExecContext(ctx, q, args...)
	if e != nil {
		return e
	}
	n, e := r.RowsAffected()
	if e != nil {
		return e
	}
	if n != 1 {
		return ErrConflict
	}
	return nil
}

var ErrAccountVersion = errors.New("account version mismatch")

func (s *Store) Login(ctx context.Context, account, password, ip string, limit int32) error {
	if _, err := s.Authenticate(ctx, account, password, ip, limit); err != nil {
		return err
	}
	name, err := accountName(account)
	if err != nil {
		return err
	}
	var trial, down sql.NullInt32
	if err = s.db.QueryRowContext(ctx, "SELECT TrialFlg,DownFlg FROM tbl_user WHERE CdKey=?", name).Scan(&trial, &down); err != nil {
		return err
	}
	if !trial.Valid || trial.Int32 != 8 {
		return ErrAccountVersion
	}
	return nil
}
