package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"testing"
)

func TestBattleHandPlan(t *testing.T) {
	weapon, shield, two := new(character.Item), new(character.Item), new(character.Item)
	shield.Fields[3] = 7
	two.Fields[5] = 1
	items := make([]*character.Item, 48)
	check := func(page, selection int, want battleHandMove) {
		t.Helper()
		if got := planBattleHands(items, page, selection); got != want {
			t.Fatal(page, selection, got, want)
		}
	}
	check(0, 255, battleHandMove{notify: -1, emit: true})
	check(2, 8, battleHandMove{})
	items[28] = weapon
	check(1, 8, battleHandMove{28, 2, 2, true})
	items[2], items[3] = shield, weapon
	check(1, 255, battleHandMove{3, 29, 29, true})
	items[2], items[3] = weapon, shield
	for i := 9; i < len(items); i++ {
		items[i] = two
	}
	check(1, 255, battleHandMove{2, 8, 8, true})
	check(1, 8, battleHandMove{28, 2, -1, true})
	items[8] = two
	check(0, 255, battleHandMove{})
	check(0, 8, battleHandMove{})
	items[3], items[8] = nil, shield
	check(0, 8, battleHandMove{8, 3, 8, true})
}
func TestBattleHandAssets(t *testing.T) {
	s, _ := visibilityServer(t)
	p := s.links[0]
	v := s.observer(p)
	l := &v.login
	l.State.ItemLimit = 28
	l.State.WhichType = 1
	old, shield, two := new(character.Item), new(character.Item), new(character.Item)
	shield.Fields[3] = 7
	two.Fields[3], two.Fields[5], two.Fields[63] = 1, 1, 1
	if !s.world.EditAssets(v.presence, l, func(l *character.Login) bool {
		l.Items = make([]*character.Item, 28)
		l.Items[2], l.Items[3], l.Items[8] = old, shield, two
		return true
	}) {
		t.Fatal("assets")
	}
	s.cfg.data.Skills = &resource.Skills{}
	if _, _, ok := s.battleHands(p, v, 8, 123); ok || l.Items[2] != old || l.Items[3] != shield || l.Items[8] != two || l.Items[9] != nil {
		t.Fatal("rollback")
	}
	s.cfg.data.Crafting = &resource.Crafting{}
	if emit, changed, ok := s.battleHands(p, v, 8, 123); !ok || !emit || !changed || l.Items[2] != two || l.Items[3] != nil || l.Items[8] != old || l.Items[9] != shield || len(v.presence.Items) != 3 {
		t.Fatal(emit, changed, ok, l.Items)
	}
}
