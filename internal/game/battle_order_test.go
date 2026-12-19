package game

import "testing"

func TestBattleCursorAndOrder(t *testing.T) {
	w, err := NewWorld(worldData(), Capacity{Connections: 1, Pets: 1, Items: 2, Objects: 1, Battles: 4})
	if err != nil {
		t.Fatal(err)
	}
	roll := func(int, int) int { t.Fatal("unexpected draw"); return 0 }
	var h [4]Handle[BattleRuntime]
	for i := range h {
		h[i], _ = w.AcquireBattle(1, roll)
	}
	for _, i := range []int{3, 0, 2} {
		w.ReleaseBattle(h[i])
	}
	h[0], _ = w.AcquireBattle(2, roll)
	if h[0].Number() != 0 {
		t.Fatal("wrap")
	}
	w.ReleaseBattle(h[0])
	h[2], _ = w.AcquireBattle(3, roll)
	if h[2].Number() != 2 {
		t.Fatal("cursor")
	}
	b, _ := w.Battle(h[2])
	for _, tc := range []struct {
		speed []int32
		order []int
	}{
		{[]int32{10, 10, 10, 10}, []int{1, 2, 3, 0}},
		{[]int32{5, 2, 8, 2}, []int{2, 0, 3, 1}},
		{[]int32{3, 3, 3, 3, 3, 3, 3, 3, 3}, []int{0, 1, 2, 3, 4, 5, 6, 7, 8}},
	} {
		b.Order = nil
		for i, n := range tc.speed {
			b.Order = append(b.Order, BattleAction{Number: i, Speed: n})
		}
		*b.AttackCount(0) = 4
		*b.Target(0) = 8
		if !b.SortOrder() || *b.AttackCount(0) != 1 || *b.Target(0) != -1 {
			t.Fatal("order reset")
		}
		for i, n := range tc.order {
			if b.Order[i].Number != n {
				t.Fatal(tc, b.Order)
			}
		}
	}
	for n := 0; n <= 42; n++ {
		b.Order = make([]BattleAction, n)
		for i := range b.Order {
			b.Order[i] = BattleAction{Number: i, Speed: int32((i*71 + n) % 13)}
		}
		if !b.SortOrder() {
			t.Fatal(n)
		}
		seen := map[int]bool{}
		for i, a := range b.Order {
			if seen[a.Number] || i > 0 && a.Speed > b.Order[i-1].Speed {
				t.Fatal(n, b.Order)
			}
			seen[a.Number] = true
		}
	}
	b.Order = make([]BattleAction, 43)
	if b.SortOrder() {
		t.Fatal("overflow")
	}
}
