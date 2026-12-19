package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/session"
	"testing"
)

func TestBackpackHandles(t *testing.T) {
	w, err := NewWorld(worldData(), Capacity{Connections: 1, Pets: 1, Items: 3, Objects: 1, Battles: 1})
	if err != nil {
		t.Fatal(err)
	}
	l := &character.Login{State: character.State{WhichType: 1, CDKey: "a", Registration: 5, Floor: 1}, Items: make([]*character.Item, 28)}
	l.Items[8] = &character.Item{Fields: [79]int32{0: 10, 9: 9, 10: 10, 63: 1}}
	p, ok := w.Enter(session.ID{Serial: 1}, character.Key{Account: "a", Registration: 5}, l)
	if !ok {
		t.Fatal("enter")
	}
	move := func(a, b int, n int32) bool {
		return w.EditAssets(p, l, func(l *character.Login) bool {
			return l.MoveInventory(a, b, n, nil, false).Changed
		})
	}
	first := p.Items[0]
	if !move(8, 9, 4) || len(p.Items) != 2 || l.Items[8].Fields[9] != 5 || l.Items[9].Fields[9] != 4 {
		t.Fatal("split")
	}
	second := p.Items[1]
	if move(8, 10, 2) || l.Items[10] != nil || l.Items[8].Fields[9] != 5 {
		t.Fatal("pool exhaustion")
	}
	if !w.EditAssets(p, l, func(l *character.Login) bool {
		replacement := *l.Items[9]
		l.Items[9] = &replacement
		return true
	}) {
		t.Fatal("replacement at capacity")
	}
	if _, ok := w.Item(second); ok || p.Items[1] == second {
		t.Fatal("stale replacement handle")
	}
	second = p.Items[1]
	if !move(9, 8, -1) || len(p.Items) != 1 || l.Items[9] != nil || l.Items[8].Fields[9] != 9 {
		t.Fatal("merge")
	}
	if _, ok := w.Item(second); ok || !move(8, 11, -1) {
		t.Fatal("release or exchange")
	}
	if item, ok := w.Item(first); !ok || item.Slot != 11 || item.Item != l.Items[11] {
		t.Fatal("ownership")
	}
	if !w.Leave(p) || len(w.items.free) != 2 {
		t.Fatal("leak")
	}
}
