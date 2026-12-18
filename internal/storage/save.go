package storage

import (
	"context"
	"database/sql"
	"errors"
)

func (s *Store) Save(ctx context.Context, l Lock, snap Snapshot, limits Limits) error {
	return s.persist(ctx, l, snap, limits, true)
}
func (s *Store) Checkpoint(ctx context.Context, l Lock, snap Snapshot, limits Limits) error {
	return s.persist(ctx, l, snap, limits, false)
}
func (s *Store) persist(ctx context.Context, l Lock, snap Snapshot, limits Limits, logout bool) error {
	if snap.key != l.Key {
		return ErrConflict
	}
	if err := snap.data.Validate(l.Key, limits); err != nil {
		return err
	}
	return s.transaction(ctx, func(tx *sql.Tx) error {
		var n int
		if err := tx.QueryRowContext(ctx, "SELECT 1 FROM tbl_lock WHERE "+owned+" FOR UPDATE", l.args()...).Scan(&n); err != nil {
			if errors.Is(err, sql.ErrNoRows) {
				return ErrConflict
			}
			return err
		}
		if logout {
			if e := unlock(ctx, tx, l, true); e != nil {
				return e
			}
		}
		return snap.data.replace(ctx, tx, l.Key)
	})
}
