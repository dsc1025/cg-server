package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"strings"
	"testing"
)

func TestWorldObjectRecords(t *testing.T) {
	s := walkServer(t)
	p := s.links[0]
	v := s.observer(p)
	add := func(kind int32, a game.Appearance) game.Handle[game.Object] {
		h, ok := s.world.Objects.Add(game.Object{Fields: [12]int32{kind, 88, 0, 41, 30, 1}})
		if !ok || kind != 3 && !s.world.Objects.SetAppearance(h, a) {
			t.Fatal("add")
		}
		return h
	}
	npc := &character.State{WhichType: 4, BaseImageNumber: 123, Dir: 6, Name: "守卫"}
	n := add(1, game.Appearance{NPC: npc, Event: 1})
	pet := &character.Pet{}
	pet.Fields[0] = 3
	pet.Fields[1] = 444
	pet.Fields[7] = 5
	pet.Text[0] = "宠"
	h := add(1, game.Appearance{Pet: pet})
	item := &character.Item{}
	item.Fields[1] = 555
	item.Fields[63] = 1
	item.Fields[9] = 3
	item.Text[1] = "药"
	i := add(2, game.Appearance{Item: item})
	g := add(3, game.Appearance{})
	for obj, want := range map[game.Handle[game.Object]]string{n: "|41|30|6|123|", h: "|41|30|5|444|", i: "|41|30|555|0|药|3", g: "|41|30|88"} {
		rec, err := s.objectRecord(obj)
		if err != nil || !strings.Contains(rec, protocol.Number(int32(obj.Number()))+want) {
			t.Fatal(rec, err)
		}
		for _, slot := range []int{0, 1} {
			out, e := s.visiblePlayers(s.links[slot].recipient)
			if e != nil || !strings.Contains(out, protocol.Escape(rec)) {
				t.Fatal(slot, rec)
			}
		}
	}
	if s.stepPlayer(p, v, 2) {
		t.Fatal("npc blocker")
	}
	pet.Fields[4], pet.Fields[5], pet.Fields[6] = 1, 41, 30
	if s.stepPet(h, 2, 90) != 0 || pet.Fields[5] != 42 || pet.Fields[72] != 1 || s.stepPet(h, 6, 90) != 6 || pet.Fields[5] != 42 || pet.Fields[7] != 6 {
		t.Fatal("pet walk")
	}
	npc.BaseImageNumber = 0
	item.Fields[4] = 4
	s.world.Objects.SetAppearance(h, game.Appearance{Pet: pet, Hidden: true})
	for _, obj := range []game.Handle[game.Object]{n, h, i} {
		if rec, _ := s.objectRecord(obj); rec != "" {
			t.Fatal(rec)
		}
	}
	s.world.Objects.Remove(n)
	s.world.Objects.Remove(h)
	if !s.stepPlayer(p, v, 2) || v.login.State.WalkCount != 1 {
		t.Fatal("step")
	}
	if s.world.Objects.Appearance(h).Pet != nil {
		t.Fatal("stale")
	}
}
