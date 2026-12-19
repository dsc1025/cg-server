package resource

import (
	"testing"

	"github.com/dsc1025/cg-server/internal/random"
)

func TestDungeonBorderMasks(t *testing.T) {
	b := parseBorders("[AA],1001\n[BB],1002\n[AB],1100")
	for mask, want := range [16]int{12, 2, 10, 1, 4, 3, -1, 6, 9, -1, 7, 8, 5, 0, 11, 12} {
		n := [9]int{4: 1001}
		for i, k := range []int{0, 2, 6, 8} {
			if mask&(1<<i) != 0 {
				n[k] = 1002
			}
		}
		a, z, p := b.pattern(n)
		if p != want {
			t.Fatal(mask, p, want)
		}
		if p < 0 {
			continue
		}
		values := b.Candidates[[3]int{a, z, p}]
		if len(values) != 1 {
			t.Fatal(mask, a, z, p, values)
		}
		got, ok := b.transform(n, func(int, int) int { t.Fatal("single candidate draw"); return 0 })
		if !ok || got != values[0] {
			t.Fatal(mask, got)
		}
	}
	b = parseBorders("@,1200,1300,1400")
	for mask, offset := range [16]int{0, 7, 9, 4, 8, 2, 1, 13, 6, 0, 3, 10, 5, 11, 12, 14} {
		n := [9]int{4: 1214}
		for i, k := range []int{1, 3, 5, 7} {
			if mask&(1<<i) != 0 {
				n[k] = 1400
			}
		}
		calls := 0
		got, ok := b.transform(n, func(a, z int) int {
			calls++
			if a != 0 || z != 1 {
				t.Fatal(a, z)
			}
			return z
		})
		want := 1300 + offset
		if mask == 0 {
			want = 1214
		}
		if !ok || calls != 1 || got != want {
			t.Fatal(mask, got, want, calls)
		}
	}
}

func TestDungeonFixedGeneration(t *testing.T) {
	b := parseBorders("@,1001,1001")
	mt := random.New(5).Selection
	before := mt
	for _, object := range []uint16{0, 10001} {
		p := FixedFloorPlan{Width: 18, Height: 22, Ground: 1001, Wall: 55, Object: object}
		m, ok := p.Generate(3, 77, 12, 8, b, &mt)
		if !ok || m.EncounterLevel != 1 || m.Sequence != 12 || m.DungeonID != 77 {
			t.Fatal(m)
		}
		for i, v := range m.Tiles {
			x, y := i%18, i/18
			wall := x >= 2 && x <= 14 && y >= 2 && y <= 13 && (x == 2 || x == 14 || y == 2 || y == 13)
			if m.Encounters[i] != 8 || wall && (object == 0 && v != 55 || m.Objects[i] != object) || !wall && m.Objects[i] != 0 {
				t.Fatal(i, v, m.Objects[i])
			}
		}
		if m.Tiles[10*18+8] != 1015 || m.Tiles[0] != 1001 {
			t.Fatal("autotile")
		}
	}
	if mt != before {
		t.Fatal("unexpected draws")
	}
	npc, ok := (FixedFloorPlan{Width: 10, Height: 10, Ground: 1001}).Generate(4, 77, 12, 65535, b, nil)
	if !ok || len(npc.Tiles) != 100 || npc.Tiles[55] != 1001 || npc.Encounters[55] != 65535 {
		t.Fatal(npc)
	}
}

func TestDungeonTemplateIsolation(t *testing.T) {
	src := &Map{ID: 15101, Width: 4, Height: 4, Tiles: make([]uint16, 16), Objects: make([]uint16, 16), Collision: make([]uint16, 16), Extension: []byte{3}, BGM: 17, Battle: 35}
	d := &Data{}
	d.Maps = Maps{{Floor: 15101}: src}
	d.Areas = []Area{{Fields: [33]int32{2: 88, 5: 15101}}, {Fields: [33]int32{5: 9}}}
	d.Encounters = []Encounter{{3: 15101, 6: 3, 7: 3}}
	tpl := DungeonTemplate{0, 15101, 1, 1}
	out, ok := tpl.Generate(d, 12, 99, 8, Point{Location{0, 20}, 3, 4})
	if !ok || out.Map.SourceFloor != 15101 || out.Map.Encounters[5] != 0 || out.Map.BGM != 17 || out.Map.Battle != 35 || out.Warps[1].To != out.Warps[0].From || out.Warps[0].SourceFlag != 8 || len(out.Areas) != 1 || out.Areas[0].Fields[3] != 99 || out.Areas[0].Fields[5] != 12 {
		t.Fatal(out)
	}
	out.Map.Tiles[0], out.Map.Objects[0], out.Map.Collision[0], out.Map.Extension[0] = 1, 2, 3, 4
	if src.Tiles[0] != 0 || src.Objects[0] != 0 || src.Collision[0] != 0 || src.Extension[0] != 3 || src.Encounters != nil || d.Areas[0].Fields[2] != 88 || len(d.Maps) != 1 {
		t.Fatal("source changed")
	}
}
