package storage

import (
	"context"
	"database/sql"
	"errors"
	"github.com/dsc1025/cg-server/internal/character"
	"strings"
	"testing"
	"time"
)

func TestShortcutTimeoutIsolation(t *testing.T) {
	c := MySQL{Host: "localhost", User: "test", Database: "cg", Charset: "utf8mb4"}
	short, err := c.shortcutConfig()
	if err != nil || short.Timeout != 3*time.Second || short.ReadTimeout != 3*time.Second || short.WriteTimeout != 3*time.Second {
		t.Fatal("shortcut timeouts", err)
	}
	main, err := c.driverConfig()
	if err != nil || main.Timeout != 10*time.Second || main.ReadTimeout != 7*24*time.Hour || main.WriteTimeout != main.ReadTimeout {
		t.Fatal("main timeouts", err)
	}
}

func TestShortcutCommitTimeout(t *testing.T) {
	lock := Lock{character.Key{Account: "alice", Registration: 7}, "game", 123}
	s := &script{owned: true, selection: map[string]Rows{shortcutSQL: {{value(0), value(123)}}}}
	p := &probe{script: s, commitErr: context.DeadlineExceeded}
	db := &Store{sql.OpenDB(p)}
	defer db.Close()
	err := db.SetShortcut(t.Context(), lock, 0, 123)
	if !errors.Is(err, ErrUncertain) || p.closed != 1 {
		t.Fatal(err, p.closed)
	}
	p.commitErr = nil
	got, err := db.ReadShortcuts(t.Context(), lock)
	if err != nil || got != (Shortcuts{123, -1, -1}) || p.opens != 2 || len(s.writes) != 1 {
		t.Fatal(err, got, s.calls)
	}
}

func TestTransferShortcuts(t *testing.T) {
	from := character.Key{Account: "alice", Registration: 7}
	for _, mode := range []string{"ok", "orphan", "failed"} {
		s := &script{guildRows: []Rows{{{value(8), value(0)}}, nil}}
		if mode == "orphan" {
			s.guildRows[1] = Rows{{value(1)}}
		}
		if mode == "failed" {
			s.fail = 11
		}
		p := &probe{script: s}
		db := &Store{sql.OpenDB(p)}
		n, err := db.Transfer(t.Context(), from, "bob")
		db.Close()
		if mode != "ok" {
			if err == nil || n != 0 || p.rollbacks != 1 || p.commits != 0 {
				t.Fatal(mode, err, s.calls)
			}
			continue
		}
		if err != nil || n != 8 || p.commits != 1 || s.calls[10] != "UPDATE tbl_character_shortcut SET CdKey=?,RegistNumber=?"+byKey {
			t.Fatal(err, n, s.calls)
		}
		args := s.writes[8]
		if args[0].Value != "bob" || args[1].Value != int64(8) || args[2].Value != "alice" || args[3].Value != int64(7) {
			t.Fatal(args)
		}
	}
}

func TestReadShortcuts(t *testing.T) {
	lock := Lock{character.Key{Account: "alice", Registration: 7}, "game", 123}
	for _, held := range []bool{false, true} {
		s := &script{owned: held, selection: map[string]Rows{shortcutSQL: {{value(1), value(123)}}}}
		p := &probe{script: s}
		db := &Store{sql.OpenDB(p)}
		got, err := db.ReadShortcuts(t.Context(), lock)
		db.Close()
		if !held {
			if err == nil || len(s.calls) != 1 || p.rollbacks != 1 {
				t.Fatal(err, s.calls)
			}
			continue
		}
		if err != nil || got != (Shortcuts{-1, 123, -1}) || p.commits != 1 || len(s.calls) != 2 || !strings.Contains(s.calls[0], owned+" FOR UPDATE") || s.calls[1] != shortcutSQL {
			t.Fatal(got, err, s.calls)
		}
	}
}

func TestSetShortcut(t *testing.T) {
	lock := Lock{character.Key{Account: "alice", Registration: 7}, "game", 123}
	for _, id := range []int32{0, 123, -1} {
		for _, mode := range []string{"ok", "lost", "failed"} {
			s := &script{owned: mode != "lost"}
			if mode == "failed" {
				s.fail = 2
			}
			p := &probe{script: s}
			db := &Store{sql.OpenDB(p)}
			err := db.SetShortcut(t.Context(), lock, 2, id)
			db.Close()
			if mode != "ok" {
				if err == nil || p.commits != 0 || p.rollbacks != 1 || mode == "lost" && len(s.writes) != 0 {
					t.Fatal(mode, err, s.calls)
				}
				continue
			}
			if err != nil || p.commits != 1 || len(s.writes) != 1 || !strings.Contains(s.calls[0], owned+" FOR UPDATE") {
				t.Fatal(err, s.calls)
			}
			args := s.writes[0]
			if args[0].Value != "alice" || args[1].Value != int64(7) || args[2].Value != int64(2) {
				t.Fatal(args)
			}
			if id == -1 {
				if !strings.HasPrefix(s.calls[1], "DELETE FROM tbl_character_shortcut") || len(args) != 3 {
					t.Fatal(s.calls, args)
				}
			} else if !strings.Contains(s.calls[1], "ON DUPLICATE KEY UPDATE") || len(args) != 5 || args[3].Value != int64(id) || args[4].Value != int64(id) {
				t.Fatal(s.calls, args)
			}
		}
	}
}
