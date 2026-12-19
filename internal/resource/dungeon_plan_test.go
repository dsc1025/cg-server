package resource

import (
	"slices"
	"testing"

	"github.com/dsc1025/cg-server/internal/random"
)

func TestDungeonOutsideWarps(t *testing.T) {
	tiles := Tiles{0: {1, 1, 1}}
	c := DungeonConfig{Fields: [116]int32{6: 10, 10: 58, 12: 20, 36: 1, 37: 1}}
	m := &Map{Width: 40, Height: 40}
	maps := Maps{{Floor: 10}: m, {Floor: 20}: m}
	end := Point{Location: Location{Floor: 20}}
	warps := map[Point]Point{end: {Location: Location{Floor: 10}, X: 22, Y: 7}}
	check := func(loc Location, x, y int) bool { _, used := warps[Point{loc, x, y}]; return !used }
	first := true
	roll := func(lo, hi int) int {
		if first && hi == 58 {
			first = false
			return hi
		}
		return lo
	}
	for _, floor := range []int32{20, 10} {
		c.Fields[12] = floor
		p, ok := c.plan(tiles, maps, check, roll, warps)
		if !ok || first || p.Positions[1] != 0 {
			t.Fatal(floor, p)
		}
		links := p.OrdinaryWarps(&c, 0, 1, [4]int{1, 2, 3, 4}, Point{})
		if len(links) != 2 || !links[0].BothWays || links[1].BothWays || links[1].To.Floor != uint32(floor) {
			t.Fatal(links)
		}
	}
	c.Fields[12] = 20
	warps[end] = Point{Location: Location{Group: 1, Floor: 42}}
	if _, ok := c.plan(tiles, maps, check, roll, warps); ok {
		t.Fatal("occupied dungeon entrance")
	}
}

func TestDungeonRoomPlan(t *testing.T) {
	c := DungeonConfig{Text: [3]string{"", "B", "F"}, Fields: [116]int32{6: 10, 7: 1, 8: 2, 9: 8, 10: 9, 12: 20, 13: 11, 14: 20, 15: 19, 16: 30, 19: 200123, 20: 124, 22: 125, 26: 126, 27: 200201, 28: 200202, 29: 203, 30: 204, 31: 205, 32: 206, 35: 1, 36: 2, 37: 3, 38: 38, 39: 42, 40: 30, 41: 34, 42: 8, 43: 11, 44: 8, 45: 12, 47: 10, 48: 15, 52: 4, 54: 1001, 55: 103, 98: 1, 99: 70, 114: 8, 115: 9}}
	tiles := Tiles{125: {3, 3}, 126: {2, 2}}
	m := &Map{Width: 50, Height: 50}
	rng := random.New(12344)
	calls := 0
	r := func(a, b int) int { calls++; return int(rng.Battle.Between(int32(a), int32(b))) }
	p, ok := c.Plan(tiles, Maps{{Floor: 10}: m, {Floor: 20}: m}, func(Location, int, int) bool { return true }, r)
	if !ok || p.Count != 2 || p.Positions != [4]int{6, 7, 19, 24} || p.Special != [9]int{2, 1, -1, -1, -1, -1, -1, -1, -1} {
		t.Fatal(p)
	}
	want := [][]DungeonRoom{{{5, 3, 8, 9}, {22, 17, 9, 8}, {24, 4, 8, 9}, {3, 17, 11, 9}}, {{22, 12, 8, 11}, {4, 11, 9, 12}}}
	for i := range 2 {
		f, ok := p.OrdinaryFloor(&c, tiles, "Mine", i, r)
		if !ok || f.Width != 38 || f.Height != 33+i || f.Border != 7 || f.Name != []string{"MineB1F|9", "MineB2F|9"}[i] || !f.Special[1-i] || f.Decorations[0].Forced != []int32{3, 0}[i] || f.Level != []int32{11, 14}[i] {
			t.Fatal(i, f)
		}
		grid := make([]uint16, f.Width*f.Height)
		rooms, ok := f.PlaceRooms(grid, r)
		if !ok || !slices.Equal(rooms, want[i]) || calls != []int{701, 1443}[i] {
			t.Fatal(i, rooms, calls)
		}
		for j, tile := range grid {
			x, y := j%f.Width, j/f.Width
			inside := slices.ContainsFunc(want[i], func(room DungeonRoom) bool {
				return x >= room.X && x < room.X+room.Width && y >= room.Y && y < room.Y+room.Height
			})
			if inside && tile != 123 || !inside && tile != 0 {
				t.Fatal(i, x, y, tile)
			}
		}
		indices, ok := f.StairRooms(rooms, rng.Selection.Shuffle)
		slices.Sort(indices)
		if !ok || len(indices) != len(rooms) {
			t.Fatal(indices)
		}
		for k, v := range indices {
			if k != v {
				t.Fatal(indices)
			}
		}
	}
	if r(1, 10000) != 3574 {
		t.Fatal("random stream")
	}
	stairs := [4]int{1, 2, 3, 4}
	prev := Point{Location{1, 101}, 3, 4}
	first := p.OrdinaryWarps(&c, 0, 101, stairs, Point{})
	last := p.OrdinaryWarps(&c, 1, 102, stairs, prev)
	if len(first) != 1 || first[0].To != (Point{Location{0, 10}, 6, 7}) || first[0].SourceImage != 202 || first[0].DestinationFlag != 4 || len(last) != 2 || last[0].To != prev || last[0].SourceImage != 206 || last[1].To != (Point{Location{0, 20}, 19, 24}) || last[1].SourceFlag != 8 {
		t.Fatal(first, last)
	}
	c.Fields[94], c.Fields[95], c.Fields[11] = 700, 1, 99
	if len(p.OrdinaryWarps(&c, 1, 102, stairs, prev)) != 1 {
		t.Fatal("boss exit")
	}
	npc, ok := p.FixedFloor(&c, "Mine", false, 103, prev)
	if !ok || npc.Width != 10 || npc.Height != 10 || npc.NPC != 770011 || npc.Exit == nil || npc.Exit.To != (Point{Location{0, 99}, 11, 20}) || npc.Exit.BothWays {
		t.Fatal(npc)
	}
	boss, ok := p.FixedFloor(&c, "Mine", true, 104, prev)
	if !ok || boss.Width != 18 || boss.Height != 22 || boss.Name != "MineB3F|9" || boss.Level != 17 || boss.NPC != 700 || boss.Exit.To != prev || boss.Wall != 124 || boss.Object != 126 {
		t.Fatal(boss)
	}
}

func TestDungeonBoundaryPlan(t *testing.T) {
	p := FloorPlan{Tiles: [8]uint16{3: 11, 4: 13, 5: 12, 6: 14}, Variation: 1, Border: 8}
	room := DungeonRoom{3, 4, 12, 10}
	next := [4]DungeonRoom{{3, 7, 12, 7}, {3, 4, 5, 10}, {3, 4, 12, 4}, {7, 4, 8, 10}}
	for i := range 4 {
		linked := [4]bool{true, true, true, true}
		linked[i] = false
		count := 0
		ok := p.Boundaries(room, linked, 0, func(v []int, n int) bool { return n == 2 && slices.Equal(v, []int{i + 1}) }, func(b DungeonBoundary) (int, bool) {
			want := room
			if count == 1 {
				want = next[i]
			}
			if b.Room != want || b.Special != (count == 0) || b.Direction != (i+count)%4+1 || int(b.Wall) != 10+b.Direction {
				t.Fatal(i, count, b)
			}
			count++
			return 7, true
		})
		if !ok || count != 4 {
			t.Fatal(i, count)
		}
	}
}

func TestDungeonTemplatePlan(t *testing.T) {
	var c DungeonConfig
	for _, tc := range []struct {
		mode int32
		want DungeonTemplate
	}{{4, DungeonTemplate{2, 15301, 30, 53}}, {5, DungeonTemplate{0, 15102, 103, 93}}, {6, DungeonTemplate{1, 15201, 97, 37}}, {7, DungeonTemplate{2, 15301, 30, 53}}} {
		c.Fields[95] = tc.mode
		tpl, ok := c.Template(func(a, b int) int { return b })
		if !ok || tpl != tc.want {
			t.Fatal(tc, tpl)
		}
		if tc.mode == 6 && tpl.Argument(8, Point{Location{0, 20}, 1, 2}) != "1,8,97,37|1,8,1,1|0,20,1,2|1|" {
			t.Fatal(tpl)
		}
	}
}
