package app

import (
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/session"
	"strings"
	"testing"
)

func TestBroadcast(t *testing.T) {
	s := server{links: map[int]*link{}}
	tab := session.NewTable(9, "", 1)
	for i := range 3 {
		e := tab.Attach("p", 0, false)
		e.BeginAuth("u")
		tab.Authenticated(e.ID, true)
		e.Select(int32(i))
		tab.Loaded(e.ID, e.Owner(), true)
		s.slots = append(s.slots, i)
		s.links[i] = &link{entry: e, owner: e.Owner(), recipient: game.Recipient{ID: e.ID, X: int32(i), Team: 1, Guild: 2, Battle: 3}}
	}
	from := s.links[0].recipient
	for scope, want := range map[game.Scope]int{game.Personal: 1, game.Nearby: 1, game.Team: 2, game.Guild: 2, game.Map: 2, game.Global: 2, game.Battle: 2} {
		a := game.Audience{Scope: scope, Source: from, Target: s.links[1].entry.ID, Radius: 1, ExcludeSelf: true}
		if got := s.broadcast(a, func(*protocol.Batch) bool { return true }); got != want {
			t.Fatal(scope, got)
		}
	}
	slow := s.links[1]
	slow.batch.Motion(strings.Repeat("a", 4095))
	if s.broadcast(game.Audience{Scope: game.Global}, func(b *protocol.Batch) bool { return b.Motion("a b") && b.Remove(62) }) != 2 || !slow.entry.Closing {
		t.Fatal("slow")
	}
	b := &s.links[2].batch
	if b.Flush(func([]byte) bool { return false }) || !b.Flush(func(data []byte) bool { return string(data) == "NI a\\Sb \nuSB 10 \n" }) {
		t.Fatal("order")
	}
	b.Flush(func([]byte) bool { t.Fatal("duplicate"); return false })
}
