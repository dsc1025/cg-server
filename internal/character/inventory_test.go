package character

import (
	"github.com/dsc1025/cg-server/internal/resource"
	"testing"
)

func TestEquipmentDisplacement(t *testing.T) {
	l := Login{State: State{WhichType: 1}, Items: make([]*Item, 10)}
	defs := new(resource.Skills)
	weapon := &Item{Fields: [79]int32{3: 1, 5: 1, 63: 1}}
	shield := &Item{Fields: [79]int32{3: 7, 63: 1}}
	old := new(Item)
	l.Items[2], l.Items[3], l.Items[8], l.Items[9] = old, shield, weapon, new(Item)
	if move := l.MoveInventory(8, 2, -1, defs, false); move.Changed || move.Message != 514 || l.Items[3] != shield || l.Items[8] != weapon {
		t.Fatal("full bag", move)
	}
	l.Items[9] = nil
	if move := l.MoveInventory(8, 2, -1, defs, false); !move.Changed || len(move.Exchanges) != 2 || l.Items[3] != nil || l.Items[9] != shield || l.Items[8] != old || l.Items[2] != weapon {
		t.Fatal("two handed", move)
	}
}

func TestPetStatesAndSwap(t *testing.T) {
	l := Login{State: State{DefaultPet: 0, PetSequences: [5]int32{5, 8}}, Pets: map[int]*Pet{0: {Skills: [10]int32{25600}}, 1: {}}}
	if _, ok := l.PlanPetStates([5]int32{2, 2}, -1); ok {
		t.Fatal("two battle pets")
	}
	if _, ok := l.PlanPetStates([5]int32{0, 16}, -1); ok {
		t.Fatal("missing display skill")
	}
	plan, ok := l.PlanPetStates([5]int32{18, 1}, -1)
	if !ok || plan.Display != 0 || plan.Battle != 0 {
		t.Fatal(plan)
	}
	if _, ok := l.PlanPetStates([5]int32{1, 2}, 0); ok {
		t.Fatal("riding pet replaced")
	}
	if !l.SwapPets(0, 3) || l.State.DefaultPet != 3 || l.Pets[0] != nil || l.Pets[3].Skills[0] != 25600 || l.State.PetSequences[0] != 5 {
		t.Fatal("swap")
	}
}
