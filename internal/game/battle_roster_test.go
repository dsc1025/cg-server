package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"testing"
)

func TestBattleAllEntryPositions(t *testing.T) {
	w, err := NewWorld(worldData(), Capacity{Connections: 5, Pets: 5, Items: 3, Objects: 6, Battles: 1, NPCs: 10})
	if err != nil {
		t.Fatal(err)
	}
	h, _ := w.AcquireBattle(123, func(lo, hi int) int { return lo })
	b, _ := w.Battle(h)
	b.Type, b.SideKind[1] = 1, 1
	for i := 0; i < 5; i++ {
		l := &character.Login{State: character.State{WhichType: 1, Position: int32(i % 2)}}
		if slot, status := b.Insert(0, 0, BattleActor{Number: i, Player: l}); slot != i || status != 0 {
			t.Fatal(i, status)
		}
		pet := &character.Pet{Fields: [73]int32{0: 3}}
		if slot, status := b.Insert(0, 0, BattleActor{Number: i + 5, Owner: i, Pet: pet}); slot != i+5 || status != 0 {
			t.Fatal(i, status)
		}
	}
	for i := 0; i < 10; i++ {
		if slot, status := b.Insert(1, 0, BattleActor{Number: 10 + i, Enemy: BattleView{Kind: 2}}); slot != i || status != 0 {
			t.Fatal(i, status)
		}
	}
	for pos := 0; pos < 20; pos++ {
		slot := pos % 10
		if pos < 10 && slot%5%2 == 1 {
			slot = (slot + 5) % 10
		}
		side := pos / 10
		e := b.AtPosition(pos)
		want := [76]int32{0: int32(pos % 10), 1: int32(side), 10: -1, 46: -1, 47: -1, 73: -1, 74: -1, 75: -1}
		if pos%10 < 5 {
			want[4] = 1
		}
		if e != &b.Roster[side][slot] || e.Fields != want || e.Actor.Number != side*10+slot || e.Actor.State != 1 || e.Actor.Cost != -1 || e.Actor.ActionFlags != 0 {
			t.Fatal(pos, e)
		}
		for _, c := range e.Actor.Commands {
			if c != (resource.Command{Action: -1, Target: -1, Tech: -1}) {
				t.Fatal(pos, c)
			}
		}
	}
	if _, code := b.Insert(1, 0, BattleActor{Number: 20, Enemy: BattleView{Kind: 2}}); code != 4 {
		t.Fatal(code)
	}
	if _, code := b.Insert(0, 0, BattleActor{Number: 20, Enemy: BattleView{Kind: 2}}); code != 5 {
		t.Fatal(code)
	}
}
