package storage

import (
	"context"
	"database/sql"
	"github.com/dsc1025/cg-server/internal/character"
	"strings"
)

const acquireMove = "INSERT INTO tbl_lock (CdKey,ServerName,RegistNumber,LoginTime) VALUES (?,'movechar',-1,0)"
const releaseMove = "DELETE FROM tbl_lock WHERE CdKey=? AND ServerName='movechar' AND RegistNumber=-1 AND LoginTime=0"

func (s *Store) MoveCharacter(ctx context.Context, k character.Key, to character.AccountID) (int32, error) {
	if !validSearch(string(k.Account), 32) || !validSearch(string(to), 32) || strings.EqualFold(string(k.Account), string(to)) || k.Registration < 0 {
		return 0, ErrConflict
	}
	var next int32
	err := s.transaction(ctx, func(tx *sql.Tx) error {
		accounts := [2]character.AccountID{min(k.Account, to), max(k.Account, to)}
		for _, id := range accounts {
			if err := one(ctx, tx, acquireMove, id); err != nil {
				return err
			}
		}
		for _, id := range accounts {
			var seq int32
			if err := tx.QueryRowContext(ctx, sequenceSQL, id).Scan(&seq); err != nil {
				return err
			}
			if id == to {
				next = seq + 1
				if next < 0 {
					return ErrConflict
				}
			}
		}
		rows, err := tx.QueryContext(ctx, occupiedSQL, to)
		if err != nil {
			return err
		}
		defer rows.Close()
		place := 0
		if rows.Next() {
			var occupied int
			if err = rows.Scan(&occupied); err != nil {
				return err
			}
			if occupied < 0 || occupied > 1 || rows.Next() {
				return ErrConflict
			}
			place = 1 - occupied
		}
		if err = rows.Err(); err != nil {
			return err
		}
		for _, table := range []string{"tbl_character", "tbl_item", "tbl_pet", "tbl_skill", "tbl_addressbook"} {
			var found int
			err = tx.QueryRowContext(ctx, "SELECT 1 FROM "+table+byKey+" LIMIT 1 FOR UPDATE", to, next).Scan(&found)
			if err == nil {
				return ErrConflict
			}
			if err != sql.ErrNoRows {
				return err
			}
		}
		if err = one(ctx, tx, "UPDATE tbl_user SET SequenceNumber=? WHERE CdKey=?", next, to); err != nil {
			return err
		}
		if err = one(ctx, tx, "UPDATE tbl_character SET CdKey=?,RegistNumber=?,DataPlaceNumber=?"+byKey, to, next, place, k.Account, k.Registration); err != nil {
			return err
		}
		for _, table := range []string{"tbl_item", "tbl_pet", "tbl_skill", "tbl_addressbook"} {
			q := "UPDATE " + table + " SET CdKey=?,RegistNumber=?"
			args := []any{to, next}
			if table == "tbl_pet" {
				q += ",NamedCdKey=?,OwnerCdKey=?"
				args = append(args, to, to)
			}
			if _, err = tx.ExecContext(ctx, q+byKey, append(args, k.Account, k.Registration)...); err != nil {
				return err
			}
		}
		for _, id := range accounts {
			if err = one(ctx, tx, releaseMove, id); err != nil {
				return err
			}
		}
		return nil
	})
	if err != nil {
		return 0, err
	}
	return next, nil
}
