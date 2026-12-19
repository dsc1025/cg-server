package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"github.com/dsc1025/cg-server/internal/session"
	"testing"
)

func TestBankBatchRollback(t *testing.T) {
	w, err := NewWorld(worldData(), Capacity{Connections: 1, Pets: 2, Items: 6, Objects: 1, Battles: 1})
	if err != nil {
		t.Fatal(err)
	}
	pet := &character.Pet{Fields: [73]int32{0: 3, 8: 2, 32: 5}, Capacity: 10}
	gear := &character.Item{Fields: [79]int32{3: 56, 63: 1, 78: 11}}
	l := &character.Login{
		State: character.State{WhichType: 1, CDKey: "a", Registration: 5, Floor: 1, ItemLimit: 10, MaxPoolItemHaveLimit: 20, MaxPoolPetHaveLimit: 5, PoolGold: 500},
		Items: make([]*character.Item, 10), Bank: map[int]*character.Item{0: {}, 1: {}},
		Pets: map[int]*character.Pet{0: pet}, BankPets: map[int]*character.Pet{},
	}
	l.Items[8] = gear
	p, ok := w.Enter(session.ID{Serial: 1}, character.Key{Account: "a", Registration: 5}, l)
	if !ok {
		t.Fatal("enter")
	}
	gearID, petID := p.Items[0], p.Pets[0]
	batch := func(args [6]int32) bool {
		return w.EditAssets(p, l, func(l *character.Login) bool {
			_, ok := l.BankBatch(args, 0, 1, 1)
			return ok
		})
	}
	if batch([6]int32{3, 0, 0, 0, 100, 0}) || l.Items[9] != nil || len(l.Bank) != 2 || l.State.PoolGold != 500 {
		t.Fatal("partial withdrawal")
	}
	equip := func() bool {
		return w.EditAssets(p, l, func(l *character.Login) bool {
			d := &resource.Data{Skills: new(resource.Skills), Crafting: new(resource.Crafting)}
			updates, _ := l.MovePetEquipment(character.EquipmentSlot{Slot: 8}, character.EquipmentSlot{Owner: 1}, 0, d, nil)
			return len(updates) > 0
		})
	}
	if equip() || pet.Equipment[0] != nil || l.Items[8] != gear || pet.Weight != 0 {
		t.Fatal("overweight")
	}
	gear.Fields[78] = 10
	if !equip() || !batch([6]int32{1, 0, 0, 1, 100, 0}) || l.BankPets[0] != pet || pet.Equipment[0] != gear || l.State.Gold != 100 {
		t.Fatal("deposit")
	}
	owned, ok := w.Item(gearID)
	if !ok || !owned.Bank || owned.Pet != petID || owned.Item != gear || owned.Owner != p.Actor {
		t.Fatal("bank ownership")
	}
	if stored, ok := w.Pet(petID); !ok || !stored.Bank || stored.Pet != pet || stored.Slot != 0 {
		t.Fatal("bank pet identity")
	}
	if !batch([6]int32{0, 1, 1, 0, 0, 100}) || l.Pets[0] != pet || l.State.Gold != 0 || l.State.PoolGold != 500 {
		t.Fatal("withdraw")
	}
	if item, ok := w.Item(gearID); !ok || item.Bank || item.Pet != petID || item.Item != gear || item.Owner != p.Actor {
		t.Fatal("carried ownership")
	}
	if carried, ok := w.Pet(petID); !ok || carried.Bank || carried.Pet != pet || carried.Slot != 0 {
		t.Fatal("carried pet identity")
	}
	if !w.EditAssets(p, l, func(l *character.Login) bool {
		l.Items[8], l.Items[9] = &character.Item{}, &character.Item{}
		return l.SwapPets(0, 4)
	}) {
		t.Fatal("swap equipped pet")
	}
	first, last := l.Items[8], l.Items[9]
	unequip := func(slot int) int32 {
		t.Helper()
		var message int32
		if w.EditAssets(p, l, func(l *character.Login) bool {
			d := &resource.Data{Skills: new(resource.Skills), Crafting: new(resource.Crafting)}
			var changes []character.EquipmentSlot
			changes, message = l.MovePetEquipment(character.EquipmentSlot{Owner: 5}, character.EquipmentSlot{Slot: slot}, 0, d, nil)
			return len(changes) != 0
		}) {
			t.Fatal("unexpected unequip", slot)
		}
		return message
	}
	if unequip(-1) != 509 || unequip(10) != 0 || unequip(8) != 516 {
		t.Fatal("unequip rejection")
	}
	carried, petOK := w.Pet(petID)
	equipped, gearOK := w.Item(gearID)
	if !petOK || !gearOK || carried.Slot != 4 || carried.Pet != pet || equipped.Pet != petID || equipped.Item != gear ||
		equipped.Owner != p.Actor || equipped.Bank || l.Pets[4] != pet || pet.Equipment[0] != gear || pet.Weight != 10 ||
		!gear.Enabled || l.Items[8] != first || l.Items[9] != last {
		t.Fatal("rejected unequip changed ownership")
	}
}
