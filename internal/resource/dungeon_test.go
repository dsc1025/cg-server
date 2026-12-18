package resource

import (
	"strings"
	"testing"
	"time"
)

func TestDungeonConfig(t *testing.T) {
	d := Data{tiles: Tiles{0: {1, 1, 1}}}
	line := "a\tb\tc" + strings.Repeat("\t0", 116)
	if d.loadDungeons("") == nil || d.loadDungeons(strings.ReplaceAll(line, "\t0", "\t8")) == nil || d.loadDungeons(line) != nil {
		t.Fatal("tiles")
	}
	c := d.Dungeon.Configs[0]
	c.Fields[36] = 2
	c.Fields[37] = 3
	c.Fields[17] = 1
	r := func(a, b int) int { return b }
	p, ok := c.Plan(d.tiles, Maps{{}: &Map{Width: 1, Height: 1}}, func(Location, int, int) bool { return true }, r)
	if !ok || p.Count != 3 || p.Special[0] != 3 || p.Special[1] != -1 {
		t.Fatal(p)
	}
	floor, ok := c.Floor(d.tiles, r)
	if !ok || floor.Border != 8 || floor.Room[0] != 8 {
		t.Fatal(floor)
	}
	times := parseTimes("0\t1\t1\t0\t0")
	now := time.Date(2026, 12, 31, 23, 59, 0, 0, time.UTC)
	a := newActive(2)
	if c.Due(now, times, a, nil) || !c.Due(now.Add(time.Minute), times, a, nil) || c.Due(now.Add(time.Minute), times, a, []int32{0}) {
		t.Fatal("midnight")
	}
	b := parseBorders("[AB],100$1,2,3,4\n[zz],10,20")
	if v, ok := b.Choose(2, 1, 10, 0, r); !ok || v != 100 || b.Overrides[[2]int{2, 1}][0] != 2 {
		t.Fatal(v)
	}
	if v, _ := b.Choose(52, 52, 12, 0, r); v != 20 {
		t.Fatal(v)
	}
	if v, _ := b.Choose(1, 1, 12, 42, r); v != 42 {
		t.Fatal(v)
	}
}
