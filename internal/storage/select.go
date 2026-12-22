package storage

import (
	"context"
	"database/sql"
	"errors"
	"github.com/go-sql-driver/mysql"
)

type Selected struct {
	Shortcuts Shortcuts

	Lock   Lock
	Trial  int32
	Bundle Bundle
	Limits Limits
}
type AccountLocked struct{ Server string }

func (AccountLocked) Error() string { return "account locked" }

const serverLockSQL = "SELECT ServerName FROM tbl_lock WHERE CdKey=? LIMIT 1"

func (s *Store) SelectCharacter(ctx context.Context, l Lock, ip string, limit int32, skills int) (Selected, error) {
	if l.Key.Account == "" || l.Server == "" || l.LoginTime < 0 || ip == "" {
		return Selected{}, ErrConflict
	}
	out := Selected{Lock: l}
	err := s.transaction(ctx, func(tx *sql.Tx) error {
		if limit != 0 {
			var count int32
			if err := tx.QueryRowContext(ctx, "SELECT COUNT(*) FROM tbl_lock2 WHERE IP=?", ip).Scan(&count); err != nil {
				return err
			}
			if count >= limit {
				return ErrIPLimit
			}
		}
		var server sql.NullString
		err := tx.QueryRowContext(ctx, serverLockSQL, l.Key.Account).Scan(&server)
		if err == nil {
			return AccountLocked{server.String}
		}
		if err != sql.ErrNoRows {
			return err
		}
		if err = acquire(ctx, tx, l, ip); err != nil {
			var mysqlErr *mysql.MySQLError
			if errors.As(err, &mysqlErr) && mysqlErr.Number == 1062 {
				return AccountLocked{}
			}
			return err
		}
		var down sql.NullInt32
		if err = tx.QueryRowContext(ctx, "SELECT TrialFlg,DownFlg FROM tbl_user WHERE CdKey=?", l.Key.Account).Scan(&out.Trial, &down); err != nil {
			return err
		}
		var b Bundle
		if b.Main, err = loadMain(ctx, tx, l.Key); err != nil {
			return err
		}
		state, err := b.Main.Decode()
		if err != nil {
			return err
		}
		out.Limits = Limits{Skills: skills, Bag: int(state.ItemLimit), BankItems: int(state.MaxPoolItemHaveLimit), BankPets: int(state.MaxPoolPetHaveLimit)}
		if err = b.loadRelations(ctx, tx, l.Key, out.Limits); err != nil {
			return err
		}
		out.Bundle = b
		out.Shortcuts, err = l.loadShortcuts(ctx, tx)
		return err
	})
	if err != nil {
		return Selected{}, err
	}
	return out, nil
}
