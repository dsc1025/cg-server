package app

import (
	"context"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/storage"
	"io"
	"testing"
)

type moveProbe struct{ calls int }

func (db *moveProbe) MoveCharacter(_ context.Context, k character.Key, to character.AccountID) (int32, error) {
	db.calls++
	if k.Account == "source" && to == "target" {
		return 10, nil
	}
	if k.Registration == 4 && k.Account == "target" && to == "source" {
		return 11, nil
	}
	return 0, storage.ErrConflict
}
func TestMoveTask(t *testing.T) {
	s, p, b := setupActor(t)
	db := new(moveProbe)
	if s.moveTask(db, p.entry, true, []string{"alice", "1", "target"}) == "queued" {
		t.Fatal("online")
	}
	for _, tc := range []struct {
		reverse, msg string
		calls        int
	}{
		{"", "MoveChar success: target registration=10.", 1},
		{"10", "MoveChar: moved to target registration=10; reverse registration refers to the character just moved.", 1},
		{"5", "MoveChar: moved to target registration=10; reverse transfer failed.", 2},
		{"4", "MoveChar success: target registration=10; source registration=11.", 2},
	} {
		args := []string{"source", "7", "target"}
		if tc.reverse != "" {
			args = append(args, tc.reverse)
		}
		db.calls = 0
		if s.moveTask(db, p.entry, true, args) != "queued" {
			t.Fatal(tc)
		}
		q := s.saves.queue
		barrier := q.submit(orderedJob{kind: jobLIST, key: character.Key{Account: "target"}, work: func(context.Context) error { return nil }})
		if barrier == nil || barrier.phase != waiting {
			t.Fatal("target bypassed transfer")
		}
		drainUntil(t, q, func() bool { return len(q.pending) == 0 })
		want := "Zd " + protocol.Escape(tc.msg) + " \n"
		out := make([]byte, len(want))
		if _, err := io.ReadFull(b, out); err != nil || string(out) != want || db.calls != tc.calls {
			t.Fatal(tc, string(out), err)
		}
	}
}
