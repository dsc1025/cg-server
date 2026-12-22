package storage

import (
	"context"
	"database/sql"
	"github.com/dsc1025/cg-server/internal/character"
)

func (s *Store) Transfer(ctx context.Context, from character.Key, to character.AccountID) (int32, error) {
	if from.Account == "" || to == "" || from.Account == to {
		return 0, ErrConflict
	}
	var next int32
	err := s.transaction(ctx, func(tx *sql.Tx) error {
		keys := [2]character.AccountID{min(from.Account, to), max(from.Account, to)}
		for _, k := range keys {
			if e := one(ctx, tx, "INSERT INTO tbl_lock (CdKey,ServerName,RegistNumber,LoginTime) VALUES (?,'movechar',-1,0)", k); e != nil {
				return e
			}
		}
		if e := one(ctx, tx, "UPDATE tbl_user SET SequenceNumber=SequenceNumber+1 WHERE CdKey=? AND SequenceNumber<2147483647", to); e != nil {
			return e
		}
		rows, e := tx.QueryContext(ctx, "SELECT u.SequenceNumber,c.DataPlaceNumber FROM tbl_user u LEFT JOIN tbl_character c ON c.CdKey=u.CdKey WHERE u.CdKey=?", to)
		if e != nil {
			return e
		}
		defer rows.Close()
		var place sql.NullInt32
		if !rows.Next() {
			if rows.Err() != nil {
				return rows.Err()
			}
			return ErrConflict
		}
		if e = rows.Scan(&next, &place); e != nil {
			return e
		}
		if rows.Next() || next < 0 {
			return ErrConflict
		}
		if e = rows.Err(); e != nil {
			return e
		}
		slot, e := freePlace(place)
		if e != nil {
			return e
		}
		var found int
		e = tx.QueryRowContext(ctx, "SELECT 1 FROM tbl_character_shortcut"+byKey+" LIMIT 1 FOR UPDATE", to, next).Scan(&found)
		if e == nil {
			return ErrConflict
		}
		if e != sql.ErrNoRows {
			return e
		}
		if e = one(ctx, tx, "UPDATE tbl_character SET CdKey=?,RegistNumber=?,DataPlaceNumber=? WHERE CdKey=? AND RegistNumber=?", to, next, slot, from.Account, from.Registration); e != nil {
			return e
		}
		if e = moveRelations(ctx, tx, from, to, next); e != nil {
			return e
		}
		for _, k := range keys {
			if e := one(ctx, tx, "DELETE FROM tbl_lock WHERE CdKey=? AND ServerName='movechar' AND RegistNumber=-1 AND LoginTime=0", k); e != nil {
				return e
			}
		}
		return nil
	})
	if err != nil {
		return 0, err
	}
	return next, nil
}

func moveRelations(ctx context.Context, tx *sql.Tx, from character.Key, to character.AccountID, next int32) error {
	for _, table := range []string{"tbl_item", "tbl_pet", "tbl_skill", "tbl_addressbook", "tbl_character_shortcut"} {
		args := []any{to, next}
		fields := "CdKey=?,RegistNumber=?"
		if table == "tbl_pet" {
			fields += ",NamedCdKey=?,OwnerCdKey=?"
			args = append(args, to, to)
		}
		if _, err := tx.ExecContext(ctx, "UPDATE "+table+" SET "+fields+byKey, append(args, from.Account, from.Registration)...); err != nil {
			return err
		}
	}
	return nil
}

func freePlace(p sql.NullInt32) (int32, error) {
	if !p.Valid {
		return 0, nil
	}
	if p.Int32 != 0 && p.Int32 != 1 {
		return 0, ErrConflict
	}
	return 1 - p.Int32, nil
}
