package storage

import (
	"context"
	"fmt"
	"time"
)

// Check the live schema without reading any account or character values.
func (s *Store) CheckSchema(ctx context.Context) error {
	ctx, cancel := context.WithTimeout(ctx, 10*time.Second)
	defer cancel()
	tables := []struct{ name, fields string }{
		{"tbl_character", mainColumns},
		{"tbl_character_shortcut", "CdKey,RegistNumber,Slot,Type,ItemId"},
		{"tbl_user", "CdKey,AccountID,AccountPassWord,EnableFlg,UseFlg,BadMsg"},
		{"tbl_lock", "CdKey,ServerName,RegistNumber,LoginTime"},
		{"tbl_lock2", "CdKey,IP"},
	}
	var b Bundle
	for _, r := range b.relations() {
		tables = append(tables, struct{ name, fields string }{r.table, r.columns})
	}
	for _, t := range tables {
		rows, e := s.db.QueryContext(ctx, "SELECT "+t.fields+" FROM "+t.name+" LIMIT 0")
		if e != nil {
			return fmt.Errorf("MySQL schema %s: %w", t.name, e)
		}
		if e = rows.Close(); e != nil {
			return e
		}
	}
	return nil
}
