package storage

import (
	"context"
	"database/sql"
	"errors"
	"github.com/dsc1025/cg-server/internal/character"
)

var ErrCharacterMissing = errors.New("delete failed guildIDNotGet")

const deleteTargetSQL = "SELECT 1 FROM tbl_character" + byKey + " FOR UPDATE"

func (s *Store) DeleteCharacter(ctx context.Context, k character.Key) error {
	if k.Account == "" {
		return ErrConflict
	}
	return s.transaction(ctx, func(tx *sql.Tx) error {
		var present int
		err := tx.QueryRowContext(ctx, "SELECT 1 FROM tbl_lock WHERE CdKey=? FOR UPDATE", k.Account).Scan(&present)
		if err == nil {
			return ErrConflict
		}
		if !errors.Is(err, sql.ErrNoRows) {
			return err
		}
		err = tx.QueryRowContext(ctx, deleteTargetSQL, k.Account, k.Registration).Scan(&present)
		if errors.Is(err, sql.ErrNoRows) {
			return ErrCharacterMissing
		}
		if err != nil {
			return err
		}
		for _, table := range []string{"tbl_character", "tbl_item", "tbl_pet", "tbl_skill", "tbl_addressbook"} {
			result, err := tx.ExecContext(ctx, "REPLACE INTO "+table+"_bak SELECT * FROM "+table+byKey, k.Account, k.Registration)
			if err != nil {
				return err
			}
			if table == "tbl_character" {
				n, err := result.RowsAffected()
				if err != nil {
					return err
				}
				if n < 1 {
					return ErrConflict
				}
			}
		}
		if err = one(ctx, tx, "DELETE FROM tbl_character"+byKey, k.Account, k.Registration); err != nil {
			return err
		}
		for _, table := range []string{"tbl_skill", "tbl_addressbook", "tbl_item", "tbl_pet", "tbl_character_shortcut"} {
			if _, err = tx.ExecContext(ctx, "DELETE FROM "+table+byKey, k.Account, k.Registration); err != nil {
				return err
			}
		}
		return nil
	})
}
