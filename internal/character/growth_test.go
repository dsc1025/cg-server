package character

import (
	"github.com/dsc1025/cg-server/internal/resource"
	"testing"
)

func TestGrowthLevels(t *testing.T) {
	d := new(resource.Data)
	a := State{WhichType: 1, Level: 1, Exp: 1000, DuelPoint: 20}
	if n, ok := a.AdvanceLevels(&d.Progression, 3, 4); !ok || n != 2 || a.Level != 3 || a.Exp != 919 || a.DuelPoint != 70 || a.LevelUpPoint != 8 {
		t.Fatal(n, ok, a.Level, a.Exp, a.DuelPoint, a.LevelUpPoint)
	}
	pet := Pet{Capacity: 2000}
	f := &pet.Fields
	f[0], f[8], f[41], f[45], f[51], f[68] = 3, 1, 81, 1<<24|2, 9300, 4
	if _, ok := pet.AdvanceLevels(nil, d, nil, 3, 63, 1, nil); ok || f[8] != 1 || f[41] != 81 {
		t.Fatal("missing random source")
	}
	calls := 0
	roll := func(lo, hi int) int {
		if lo != -60 || hi != 60 {
			t.Fatal(lo, hi)
		}
		calls++
		return 0
	}
	n, ok := pet.AdvanceLevels(nil, d, nil, 3, 63, 1, roll)
	if !ok || n != 2 || calls != 10 || f[8] != 3 || f[41] != 0 || f[11] != 8 || f[15] != 16 || f[42] != 2 || f[51] != 10000 || pet.Capacity != 2014 {
		t.Fatal(n, ok, calls, f, pet.Capacity)
	}
}

func TestGrowthAllocation(t *testing.T) {
	d := &resource.Data{Skills: new(resource.Skills), Crafting: new(resource.Crafting)}
	l := Login{State: State{WhichType: 1, Level: 10, Vital: 100, Str: 100, LevelUpPoint: 2}}
	a := &l.State
	for _, index := range []int32{-1, 5} {
		if changed, err := l.AllocatePoint(nil, index, d, nil); err != nil || changed {
			t.Fatal(index, changed, err)
		}
	}
	a.DataFlags1 = 1
	if changed, err := l.AllocatePoint(nil, 0, d, nil); changed || err != nil {
		t.Fatal("locked", err)
	}
	a.DataFlags1 = 0
	a.Penalty = 6
	if changed, err := l.AllocatePoint(nil, 0, d, nil); changed || err == nil || a.Vital != 100 || a.LevelUpPoint != 2 {
		t.Fatal("rollback", err)
	}
	a.Penalty = 0
	if changed, err := l.AllocatePoint(nil, 0, d, nil); !changed || err != nil || a.Vital != 200 || a.LevelUpPoint != 1 || l.Status.Attributes[0] != 200 {
		t.Fatal("allocation", err)
	}
	if changed, err := l.AllocatePoint(nil, 0, d, nil); changed || err != nil || a.LevelUpPoint != 1 {
		t.Fatal("limit", err)
	}
	if !a.ResetPoints() || a.LevelUpPoint != 4 || a.Vital != 0 || a.Str != 0 {
		t.Fatal("reset")
	}
}
