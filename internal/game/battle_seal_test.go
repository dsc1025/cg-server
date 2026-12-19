package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"reflect"
	"testing"
)

func TestBattleSealOwnership(t *testing.T) {
	for _, full := range []bool{false, true} {
		q, l := skillAttackFixture(t, 9, "")
		w, err := NewWorld(q.data, Capacity{Connections: 1, Pets: 5, NPCs: 1, Objects: 2, Items: 2, Battles: 1})
		if err != nil {
			t.Fatal(err)
		}
		var key character.Key
		owner, _ := w.players.Acquire(Actor{Key: key})
		p := &Presence{Actor: owner}
		w.byKey[key] = p
		l.State.ItemLimit = 28
		l.State.Album[0] = 1
		l.State.MainJob = 90
		l.Items = make([]*character.Item, 28)
		card := &character.Item{}
		card.Fields[9], card.Fields[45], card.Fields[46], card.Fields[47], card.Fields[63] = 2, 3, 200, 200, 1
		card.Text[3], card.Text[7] = "10", "IuSl"
		l.Items[8] = card
		h, _ := w.items.Acquire(OwnedItem{Owner: owner, Slot: 8, Item: card})
		p.Items = []Handle[OwnedItem]{h}
		if full {
			l.Pets = map[int]*character.Pet{0: {}, 1: {}, 2: {}, 3: {}, 4: {}}
		}
		q.data.Enemies = &resource.Enemies{Enemies: []resource.Enemy{{Fields: [46]int32{10: 1}}}, Bases: []resource.EnemyBase{{Name: "pet", Fields: [45]int32{0: 17, 32: 1, 35: 100, 36: -1, 37: 101}}}}
		a, d := &q.Entry(1).Actor, &q.Entry(2).Actor
		a.State, a.Commands[0].Tech = 3, 8
		d.Enemy.Level, d.Enemy.HP, d.Enemy.FP = 2, 3, 4
		npc, _ := w.npcs.Acquire(NPC{})
		d.Spawn = &BattleSpawn{Slot: npc, BattleEnemy: &character.BattleEnemy{Level: 2, ID: "original", Initial: resource.EnemyAttributes{Attributes: [5]int32{200, 300}, Allocation: [5]int32{3, 2}, Rank: 4}}}
		var draws [][2]int
		q.roll = func(lo, hi int) int { draws = append(draws, [2]int{lo, hi}); return lo }
		w.BindCapture(&q.notices)
		q.notices.CapturePet = func(number int, enemy *BattleActor) int {
			return w.CapturePet(q.BattleRuntime, p, l, character.PetFactory{Data: q.data}, enemy)
		}
		q.notices.CaptureRefresh = func(number, slot int) bool {
			return number == 1 && slot == 0 && q.Entry(2) == nil && l.State.CaptureCount == 1
		}
		q.notices.EquipmentChange = func(number, pet, slot int) bool { card.Fields[9]--; return number == 1 && pet == -1 && slot == 8 }
		if !q.battleItemAction(0, ReadBattleRules(nil)) || card.Fields[9] != 1 {
			t.Fatal(full, string(q.Output), draws)
		}
		_, live := w.npcs.Lookup(npc)
		if full {
			if !live || q.Entry(2) == nil || l.State.GetPetCount != 0 || len(draws) != 0 || string(q.Output) != "ITM|e6|a0|dA|0|" {
				t.Fatal("full", string(q.Output), draws)
			}
			continue
		}
		if live || l.State.GetPetCount != 1 || len(p.Pets) != 1 || string(q.Output) != "ITM|e6|a0|dA|1|" || !reflect.DeepEqual(draws, [][2]int{{0, 99}, {0, 4}}) {
			t.Fatal(live, string(q.Output), draws)
		}
		owned, ok := w.Pet(p.Pets[0])
		pet := l.Pets[0]
		if !ok || owned.Pet != pet || owned.Owner != owner || pet.UUID != "original" || pet.Fields[53] != 2 || pet.Fields[9] != 3 || pet.Fields[10] != 4 || pet.Fields[11] != 200 || pet.Fields[67] != 4 || pet.Bonus[0] != 3 || pet.Skills[2] != 101 || pet.Sequences[2] != 1 {
			t.Fatal(owned, pet)
		}
		if q.AdvanceRound() || q.Winner != 0 || q.Phase != 3 {
			t.Fatal(q.Winner, q.Phase)
		}
	}
}
