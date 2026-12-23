package storage

import (
	"context"
	"database/sql"
	"github.com/go-sql-driver/mysql"
	"time"
)

const ShortcutCount = 3

type Shortcuts [ShortcutCount]int32

func (c MySQL) shortcutConfig() (*mysql.Config, error) {
	cfg, err := c.driverConfig()
	if err != nil {
		return nil, err
	}
	// Commit and rollback have no context argument; bound their socket operations too.
	cfg.Timeout, cfg.ReadTimeout, cfg.WriteTimeout = 3*time.Second, 3*time.Second, 3*time.Second
	return cfg, nil
}

func OpenShortcuts(c MySQL) (*Store, error) {
	cfg, err := c.shortcutConfig()
	if err != nil {
		return nil, err
	}
	connector, err := mysql.NewConnector(cfg)
	if err != nil {
		return nil, err
	}
	db := sql.OpenDB(connector)
	db.SetMaxOpenConns(2)
	db.SetMaxIdleConns(1)
	db.SetConnMaxIdleTime(5 * time.Minute)
	return &Store{db}, nil
}

const shortcutSQL = "SELECT Slot,ItemId FROM tbl_character_shortcut" + byKey + " AND Type=1"

func (l Lock) loadShortcuts(ctx context.Context, tx *sql.Tx) (Shortcuts, error) {
	out := Shortcuts{-1, -1, -1}
	rows, err := tx.QueryContext(ctx, shortcutSQL, l.Key.Account, l.Key.Registration)
	if err != nil {
		return out, err
	}
	defer rows.Close()
	for rows.Next() {
		var slot int
		var id int32
		if err := rows.Scan(&slot, &id); err != nil {
			return out, err
		}
		if slot >= 0 && slot < len(out) && id >= 0 {
			out[slot] = id
		}
	}
	return out, rows.Err()
}

func (l Lock) lockShortcuts(ctx context.Context, tx *sql.Tx) error {
	var present int
	return tx.QueryRowContext(ctx, "SELECT 1 FROM tbl_lock WHERE "+owned+" FOR UPDATE", l.args()...).Scan(&present)
}

func (s *Store) ReadShortcuts(ctx context.Context, l Lock) (Shortcuts, error) {
	var out Shortcuts
	err := s.transaction(ctx, func(tx *sql.Tx) error {
		if err := l.lockShortcuts(ctx, tx); err != nil {
			return err
		}
		var err error
		out, err = l.loadShortcuts(ctx, tx)
		return err
	})
	return out, err
}

func (s *Store) SetShortcut(ctx context.Context, l Lock, slot, id int32) error {
	if l.Key.Account == "" || slot < 0 || slot >= ShortcutCount || id < -1 {
		return ErrConflict
	}
	return s.transaction(ctx, func(tx *sql.Tx) error {
		if err := l.lockShortcuts(ctx, tx); err != nil {
			return err
		}
		return l.writeShortcut(ctx, tx, slot, id)
	})
}

func (s *Store) SwapShortcuts(ctx context.Context, l Lock, from, to, source, target int32) error {
	if l.Key.Account == "" || from < 0 || from >= ShortcutCount || to < 0 || to >= ShortcutCount || from == to || source < 0 || target < -1 {
		return ErrConflict
	}
	return s.transaction(ctx, func(tx *sql.Tx) error {
		if err := l.lockShortcuts(ctx, tx); err != nil {
			return err
		}
		items, err := l.loadShortcuts(ctx, tx)
		if err != nil {
			return err
		}
		if items[from] != source || items[to] != target {
			return ErrConflict
		}
		if err := l.writeShortcut(ctx, tx, from, target); err != nil {
			return err
		}
		return l.writeShortcut(ctx, tx, to, source)
	})
}

func (l Lock) writeShortcut(ctx context.Context, tx *sql.Tx, slot, id int32) error {
	if id == -1 {
		_, err := tx.ExecContext(ctx, "DELETE FROM tbl_character_shortcut"+byKey+" AND Slot=?", l.Key.Account, l.Key.Registration, slot)
		return err
	}
	_, err := tx.ExecContext(ctx, "INSERT INTO tbl_character_shortcut (CdKey,RegistNumber,Slot,Type,ItemId) VALUES (?,?,?,1,?) ON DUPLICATE KEY UPDATE Type=1,ItemId=?", l.Key.Account, l.Key.Registration, slot, id, id)
	return err
}
