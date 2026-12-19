package app

import (
	"context"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/resource"
	"github.com/dsc1025/cg-server/internal/session"
	"github.com/dsc1025/cg-server/internal/storage"
	"io"
	"strings"
	"testing"
	"time"
)

type selectionFixture struct {
	row    storage.ListColumns
	locked bool
}

func (f *selectionFixture) CreateCharacter(_ context.Context, _ character.AccountID, b storage.Bundle, _ uint32) (int32, error) {
	if f.row[0].Valid {
		return 0, storage.ErrDuplicateName
	}
	f.row = b.Main.ListColumns()
	f.row[1] = storage.Cell{Text: "62", Valid: true}
	return 62, nil
}
func (f *selectionFixture) ListCharacters(context.Context, character.AccountID, string, int32) (storage.CharacterList, error) {
	return storage.CharacterList{Locked: f.locked, Trial: 8, Entries: []storage.ListColumns{f.row}}, nil
}
func TestSelectionFlow(t *testing.T) {
	s, p, b := authServer(t, nil)
	e := p.entry
	p.login.cdkey = "alice"
	db := new(selectionFixture)
	s.route.handlers["creation"] = s.createCharacter(db)
	if status, reply := s.route.route(e, e.Owner(), []byte("aSEl 1 Alice \n"), time.Now()); status != handled || string(reply) != string(creationResponse(false, -1, "authorization required\n")) || len(s.saves.queue.pending) != 0 {
		t.Fatal("unauthorized creation", status, string(reply))
	}
	if !e.BeginAuth("alice") || !s.table.Authenticated(e.ID, true) {
		t.Fatal("login")
	}
	s.cfg.data = &resource.Data{Items: &resource.Items{Index: map[int32]int{9200: 0}, Templates: []resource.Template{{Fields: [79]int32{9200}}}}}
	s.itemRoll = func(lo, hi int) int { return lo }
	s.route.handlers["list"] = s.listCharacters(db)
	run := func(line, want string) {
		t.Helper()
		status, reply := s.route.route(e, e.Owner(), []byte(line), time.Now())
		if status != handled || reply != nil {
			t.Fatal(status, string(reply))
		}
		drainUntil(t, s.saves.queue, func() bool { return len(s.saves.queue.pending) == 0 })
		buf := make([]byte, len(want))
		if _, err := io.ReadFull(b, buf); err != nil || string(buf) != want || e.Phase() != session.Selecting {
			t.Fatal(string(buf), err, e.Phase())
		}
	}
	create := "aSEl 1 Alice " + protocol.Number(100002) + " a f f 0 0 0 a 0 0 0 \n"
	if status, reply := s.route.route(e, e.Owner(), []byte("aSEl\n"), time.Now()); status != handled || !strings.HasPrefix(string(reply), "DZ failed -1 ") || e.Phase() != session.Selecting || len(s.saves.queue.pending) != 0 {
		t.Fatal("short creation", status, string(reply))
	}
	run(create, "DZ successful 10  \n")
	run(create, "DZ failed -1 DuplicateCharName \n")
	db.locked = true
	run("Gp \n", "Daj 1 locked \n")
	db.locked = false
	run("Gp \n", "PfM 8 \nDaj 0 "+protocol.Escape("Alice|"+strings.Join([]string{"1", "10", "1", "15", "15", "0", "0", "0", "0", "0", "0", "0", "0", "Alice", "62", "?", "0", "100002", "-1"}, "\\z")+"|")+" \n")
}
