package resource

import (
	"testing"

	"github.com/dsc1025/cg-server/internal/random"
)

func TestDungeonFloorSequence(t *testing.T) {
	d := Data{tiles: Tiles{0: {2: 1}, 1: {1, 1, 1}, 3: {1, 1, 0}}}
	c := DungeonConfig{Fields: [116]int32{0: 77, 6: 42, 12: 43, 19: 1, 20: 2, 21: 9, 22: 3, 23: 3, 24: 3, 25: 3, 26: 3, 38: 16, 39: 16, 40: 16, 41: 16, 42: 10, 43: 10, 44: 10, 45: 10, 47: 4, 48: 10}}
	plan := DungeonPlan{Count: 3, Positions: [4]int{1, 2, 3, 4}, Special: [9]int{2}}
	streams := random.New(12344)
	rng := &random.Dungeon{Floor: streams.Battle, Shuffle: streams.Selection}
	prev := Point{Location{0, 42}, 1, 2}
	for i, tc := range []struct {
		stairs     [4]int
		special    [2]int
		background int
		floor      int32
		shuffle    uint32
	}{
		{[4]int{7, 7, 8, 8}, [2]int{-1, -1}, 28, 8761, 943029000},
		{[4]int{7, 8, 7, 5}, [2]int{9, 8}, 19, 9259, 2018565548},
		{[4]int{8, 8, 7, 4}, [2]int{-1, -1}, 26, 7265, 2498892723},
	} {
		id := uint32(i + 10)
		out, err := d.GenerateFloor(t.Context(), &c, &plan, "Mine", i, id, 25, uint16(i), prev, rng)
		if err != nil {
			t.Fatal(i, err)
		}
		if out.Stairs != tc.stairs || out.Special[0] != tc.special || out.Attempts != 1 || out.Warps[0].To != prev {
			t.Fatal(i, out)
		}
		a, b := [2]int{out.Stairs[0], out.Stairs[1]}, [2]int{out.Stairs[2], out.Stairs[3]}
		probe := dungeonPositions{m: out.Map, tiles: d.tiles}
		if !probe.connected(a, b) || !probe.connected(b, a) {
			t.Fatal("unreachable", i)
		}
		prev = Point{Location{1, id}, b[0], b[1]}
		if i == 2 && (len(out.Warps) != 2 || out.Warps[1].From != prev || out.Warps[1].To != (Point{Location{0, 43}, 3, 4})) {
			t.Fatal("exit", out.Warps)
		}
		bg := 0
		for _, v := range out.Map.Objects {
			if v == 9 {
				bg++
			}
		}
		copyRNG := *rng
		x, y := copyRNG.Floor.Between(1, 10000), copyRNG.Shuffle.Next()
		if bg != tc.background || x != tc.floor || y != tc.shuffle {
			t.Fatal(i, bg, x, y)
		}
	}
}

func TestGenerateDungeonFloor(t *testing.T) {
	d := Data{tiles: Tiles{0: {2: 1}, 1: {1, 1, 1}, 3: {1, 1, 0}, 10011: {2, 2, 1}}}
	c := DungeonConfig{Fields: [116]int32{0: 77, 6: 42, 19: 1, 20: 2, 21: 9, 22: 3, 23: 3, 24: 3, 25: 3, 26: 3, 38: 16, 39: 16, 40: 16, 41: 16, 42: 10, 43: 10, 44: 10, 45: 10, 47: 4, 48: 6, 54: 10011, 56: 101}}
	plan := DungeonPlan{Count: 1, Positions: [4]int{1, 2}, Special: [9]int{1}, Decorations: []DecorationGroup{{Forced: 1, Slots: []int{0}}}}
	streams := random.New(12344)
	rng := &random.Dungeon{Floor: streams.Battle, Shuffle: streams.Selection}
	result, err := d.GenerateFloor(t.Context(), &c, &plan, "Mine", 0, 17, 25, 13, Point{}, rng)
	if err != nil {
		t.Fatal(err)
	}
	if result.Attempts != 1 || result.Stairs != [4]int{7, 7, 8, 8} || result.Special[0] != [2]int{9, 8} || result.Special[1] != [2]int{-1, -1} || result.Map.SourceFloor != -1 || result.Map.DungeonID != 77 || result.Map.Sequence != 25 || result.Warps[0].To != (Point{Location{0, 42}, 1, 2}) {
		t.Fatal(result)
	}
	// Even one isolated room searches all four directions before checking connectivity.
	for range 20 {
		streams.Selection.Between(0, 3)
	}
	for range 4 {
		for range 16 {
			streams.Selection.Between(0, 7)
		}
		for n := int32(6); n > 0; n-- {
			for range 2 * n {
				streams.Selection.Between(0, n-1)
			}
		}
	}
	if rng.Shuffle != streams.Selection {
		t.Fatal("shuffle state")
	}
	if next := rng.Floor.Between(1, 10000); next != 4407 {
		t.Fatal("floor state", next)
	}
	background := 0
	for i, v := range result.Map.Tiles {
		x, y := i%16, i/16
		if result.Map.Encounters[i] != 13 {
			t.Fatal("encounter", i)
		}
		object := result.Map.Objects[i]
		switch {
		case x < 3 || x > 12 || y < 3 || y > 12:
			if v != 2 || object != 0 && object != 9 {
				t.Fatal("background", x, y)
			}
			if object == 9 {
				background++
			}
		case x == 3 || x == 12 || y == 3 || y == 12:
			if v != 1 || object != 3 {
				t.Fatal("wall", x, y)
			}
		case x == 9 && y == 5:
			if v != 1 || object != 10011 {
				t.Fatal("anchor", x, y, v, object)
			}
		default:
			if v != 1 || object != 0 {
				t.Fatal("ground", x, y)
			}
		}
	}
	if background != 28 {
		t.Fatal(background)
	}
	c.Fields[38], c.Fields[39] = 12, 12
	before := rng.Floor
	result, err = d.GenerateFloor(t.Context(), &c, &plan, "Mine", 0, 17, 26, 13, Point{}, rng)
	if err != ErrDungeonGeneration || result.Map != nil || len(d.Maps) != 0 {
		t.Fatal("failed publication", err)
	}
	for range 11 {
		for range 20 {
			before.Between(3, -1)
		}
		for range 192 {
			before.Between(0, 5)
		}
	}
	if before != rng.Floor {
		t.Fatal("retry draws")
	}
}
