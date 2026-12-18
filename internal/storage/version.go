package storage

import (
	"context"
	"database/sql"
	"strings"
)

func (s *Store) SetTrial(ctx context.Context, account string, trial int32) error {
	if account == "" || trial < 0 || trial > 8 {
		return ErrConflict
	}
	return s.transaction(ctx, func(tx *sql.Tx) error {
		var old sql.NullInt32
		if err := tx.QueryRowContext(ctx, "SELECT TrialFlg FROM tbl_user WHERE CdKey=? FOR UPDATE", account).Scan(&old); err != nil {
			return err
		}
		if old.Valid && old.Int32 == trial {
			return nil
		}
		return one(ctx, tx, "UPDATE tbl_user SET TrialFlg=? WHERE CdKey=?", trial, account)
	})
}
func (s *Store) ResetProduct(ctx context.Context, key string) error {
	if len(key) < 1 || len(key) > 63 || strings.ContainsAny(key, " \x00\r\n") {
		return ErrConflict
	}
	return s.transaction(ctx, func(tx *sql.Tx) error {
		var used int32
		if err := tx.QueryRowContext(ctx, "SELECT UseFlg FROM tbl_product WHERE ProductKey=? FOR UPDATE", key).Scan(&used); err != nil {
			return err
		}
		if used == 0 {
			return nil
		}
		return one(ctx, tx, "UPDATE tbl_product SET UseFlg=0 WHERE ProductKey=?", key)
	})
}
func (s *Store) Upgrade(ctx context.Context, account, key string, mode, now int32) error {
	if account == "" || len(key) < 1 || len(key) > 31 || strings.ContainsAny(key, " \\\x00\r\n") {
		return ErrConflict
	}
	var version int
	var predicate, product string
	switch mode {
	case 1, 2:
		version = 4
		if mode == 2 {
			version = 6
		}
		predicate = "ExpFlg=0 AND TrialFlg IN (0,2)"
		product = "UPDATE tbl_product SET UseFlg=1,VerUpdate=?,LinkCdKey=? WHERE ProductKey=?"
	case 4:
		version = 7
		predicate = "TrialFlg=6"
		product = "UPDATE tbl_puk2 SET UseFlg=1,VerUpdate=?,LinkCdKey=? WHERE Puk2Key=?"
	case 5:
		version = 8
		predicate = "TrialFlg=7"
		product = "UPDATE tbl_puk3 SET UseFlg=1,VerUpdate=?,LinkCdKey=? WHERE Puk3Key=?"
	default:
		return ErrConflict
	}
	return s.transaction(ctx, func(tx *sql.Tx) error {
		if err := one(ctx, tx, "UPDATE tbl_user SET TrialFlg=? WHERE CdKey=? AND "+predicate, version, account); err != nil {
			return err
		}
		return one(ctx, tx, product+" AND Kind=? AND UseFlg<1 AND EnableFlg<>0", now, account, key, mode)
	})
}
