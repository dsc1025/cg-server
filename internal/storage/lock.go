package storage

import (
	"context"
	"database/sql"
	"github.com/dsc1025/cg-server/internal/character"
)

type Lock struct {
	Key       character.Key
	Server    string
	LoginTime int32
}

func (s *Store) Acquire(ctx context.Context, l Lock, ip string) error {
	return s.transaction(ctx, func(tx *sql.Tx) error { return acquire(ctx, tx, l, ip) })
}
func acquire(ctx context.Context, tx *sql.Tx, l Lock, ip string) error {
	if e := one(ctx, tx, "INSERT INTO tbl_lock (CdKey,ServerName,RegistNumber,LoginTime) VALUES (?,?,?,?)", l.Key.Account, l.Server, l.Key.Registration, l.LoginTime); e != nil {
		return e
	}
	return one(ctx, tx, "INSERT INTO tbl_lock2 (CdKey,IP) VALUES (?,?)", l.Key.Account, ip)
}

const owned = "CdKey=? AND ServerName=? AND RegistNumber=? AND LoginTime=?"

func (l Lock) args() []any { return []any{l.Key.Account, l.Server, l.Key.Registration, l.LoginTime} }
func unlock(ctx context.Context, tx *sql.Tx, l Lock, require bool) error {
	r, err := tx.ExecContext(ctx, "DELETE FROM tbl_lock WHERE "+owned, l.args()...)
	if err != nil {
		return err
	}
	n, err := r.RowsAffected()
	if err != nil {
		return err
	}
	if n == 0 && !require {
		return nil
	}
	if n != 1 {
		return ErrConflict
	}
	_, err = tx.ExecContext(ctx, "DELETE FROM tbl_lock2 WHERE CdKey=?", l.Key.Account)
	return err
}
func (s *Store) UnlockSelection(ctx context.Context, l Lock) error {
	return s.transaction(ctx, func(tx *sql.Tx) error { return unlock(ctx, tx, l, false) })
}
func (s *Store) Unlock(ctx context.Context, key character.AccountID) error {
	return s.transaction(ctx, func(tx *sql.Tx) error {
		if _, e := tx.ExecContext(ctx, "DELETE FROM tbl_lock WHERE CdKey=?", key); e != nil {
			return e
		}
		_, e := tx.ExecContext(ctx, "DELETE FROM tbl_lock2 WHERE CdKey=?", key)
		return e
	})
}
