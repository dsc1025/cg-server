package storage

import (
	"context"
	"database/sql"
	"fmt"
	"strings"
	"unicode/utf8"
)

const byCDKey = "SELECT u.CdKey,u.AccountID,u.SequenceNumber,u.EnableFlg,u.UseFlg,u.BadMsg,u.TrialFlg,u.DownFlg,u.ExpFlg,c.Name,c.RegistNumber,c.Lv,c.Fame,c.MainJob,c.DuelPoint,c.CdKey FROM tbl_user u INNER JOIN tbl_character c ON c.CdKey=u.CdKey WHERE u.CdKey=? ORDER BY c.RegistNumber"
const byAccount = "SELECT CdKey,AccountID,SequenceNumber,EnableFlg,UseFlg,BadMsg,TrialFlg,DownFlg,ExpFlg FROM tbl_user WHERE AccountID=? ORDER BY CdKey"

func validSearch(v string, n int) bool {
	return len(v) > 0 && len(v) <= n && utf8.ValidString(v) && !strings.ContainsAny(v, " \x00\r\n\t")
}
func (s *Store) LookupAccount(ctx context.Context, key string, cdkey bool) (string, error) {
	query, limit := byAccount, 42
	if cdkey {
		query, limit = byCDKey, 32
	}
	if !validSearch(key, limit) {
		return "", ErrConflict
	}
	rows, err := s.db.QueryContext(ctx, query, key)
	if err != nil {
		return "", err
	}
	defer rows.Close()
	var out strings.Builder
	omitted := 0
	for rows.Next() {
		if omitted > 0 {
			omitted++
			continue
		}
		var k, id, name, owner sql.NullString
		var n [12]sql.NullInt32
		args := []any{&k, &id}
		for i := 0; i < 7; i++ {
			args = append(args, &n[i])
		}
		if cdkey {
			args = append(args, &name, &n[7], &n[8], &n[9], &n[10], &n[11], &owner)
		}
		if err = rows.Scan(args...); err != nil {
			return "", err
		}
		var row string
		if out.Len() == 0 || !cdkey {
			if !id.Valid {
				id.String = "NULL"
			}
			row = fmt.Sprintf("CdKey=%s\nSequenceNumber=%d\nAccountID=%s\nEnableFlg=%d\nUseFlg=%d\nBadMsg=%d\nTrialFlg=%d\nDownFlg=%d\nExpFlg=%d, ", k.String, n[0].Int32, id.String, n[1].Int32, n[2].Int32, n[3].Int32, n[4].Int32, n[5].Int32, n[6].Int32)
		}
		if cdkey && name.Valid {
			row += fmt.Sprintf("CdKey=%s\nName=%s\nRegistNumber=%d\nLv=%d\nFame=%d\nMainJob=%d\nDuelPoint=%d, ", owner.String, name.String, n[7].Int32, n[8].Int32, n[9].Int32, n[10].Int32, n[11].Int32)
		}
		if len(row) >= 640 {
			return "", ErrConflict
		}
		if out.Len()+len(row)+len("\nAdditional matches omitted: ")+25 > 4096 {
			omitted++
			continue
		}
		out.WriteString(row)
	}
	if err = rows.Err(); err != nil {
		return "", err
	}
	if omitted != 0 {
		fmt.Fprintf(&out, "\nAdditional matches omitted: %d", omitted)
	}
	return out.String(), nil
}

const readID = "SELECT AccountID FROM tbl_user WHERE CdKey=? FOR UPDATE"
const conflictID = "SELECT CdKey FROM tbl_user WHERE AccountID=? AND CdKey<>? LIMIT 1 FOR UPDATE"

func (s *Store) ChangeAccountID(ctx context.Context, target, id string) error {
	if !validSearch(target, 32) || !validSearch(id, 42) {
		return ErrConflict
	}
	return s.transaction(ctx, func(tx *sql.Tx) error {
		var old sql.NullString
		if err := tx.QueryRowContext(ctx, readID, target).Scan(&old); err != nil {
			return err
		}
		var other string
		err := tx.QueryRowContext(ctx, conflictID, id, target).Scan(&other)
		if err == nil {
			return ErrConflict
		}
		if err != sql.ErrNoRows {
			return err
		}
		if old.Valid && old.String == id {
			return nil
		}
		return one(ctx, tx, "UPDATE tbl_user SET AccountID=? WHERE CdKey=?", id, target)
	})
}
