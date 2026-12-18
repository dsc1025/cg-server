package resource

import (
	"github.com/dsc1025/cg-server/internal/random"
	"slices"
	"testing"
)

func formationFixture() (*Enemies, Encounter, [10]int) {
	var g EnemyGroup
	var enc Encounter
	var p [10]int
	for i := range p {
		p[i] = -1
		g.Enemies[i] = -1
		enc[14+i] = -1
	}
	enc[10], enc[14], enc[24] = 6, 42, 1
	g.Fields[0], g.Fields[1], g.Fields[2] = 42, -1, -1
	g.Enemies[0], g.Enemies[1] = 0, 1
	g.Fields[13], g.Fields[14] = 2, 3
	e := &Enemies{Groups: []EnemyGroup{g}, Enemies: make([]Enemy, 2), Bases: make([]EnemyBase, 2)}
	e.Enemies[0].Fields[5], e.Enemies[1].Fields[5] = 6, 6
	e.Enemies[1].Base = 1
	e.Bases[1].Fields[31] = 1
	return e, enc, p
}
func TestFormationSeed(t *testing.T) {
	e, enc, p := formationFixture()
	rng := random.New(42)
	var calls [][2]int
	draw := func(a, b int) int {
		calls = append(calls, [2]int{a, b})
		return int(rng.Selection.Between(int32(a), int32(b)))
	}
	e.Enemies[0].Fields[41] = 1
	e.Enemies[0].Fields[4] = 1
	f, ok := e.Formation(enc, func(int32) bool { return false }, draw, p)
	if len(calls) != 23 || !slices.Equal(calls[:3], [][2]int{{1, 6}, {0, 4}, {0, 2}}) || f.Count != 3 || f.Enemies[2] != 1 || f.Positions != [10]int{0, 4, 7, 3, 1, 2, 9, 5, 8, 6} {
		t.Fatal(f, calls)
	}
	for _, call := range calls[3:] {
		if call != [2]int{0, 9} {
			t.Fatal(call)
		}
	}
	if !ok || f.Count < 2 || !slices.Equal(f.Enemies[:2], []int{0, 0}) {
		t.Fatal(f)
	}
	calls = nil
	allocation, ok := EnemyAllocation(20, func(a, b int) int { return int(rng.Pet.Between(int32(a), int32(b))) }, draw)
	if !ok || allocation != 0x43040 || !slices.Equal(calls, [][2]int{{0, 3124}, {0, 4}, {0, 4}, {0, 4}, {0, 3}, {0, 3}}) {
		t.Fatal(allocation, calls)
	}
}
func TestEnemyAttributesAndLines(t *testing.T) {
	var b EnemyBase
	b.Fields[1], b.Fields[2] = 2, 3
	copy(b.Fields[4:], []int32{0, 20, 20, 20, 35})
	bonus := [10]int{1, 1, 1, 1, 1, 1, 1, 1, 1, 1}
	for _, guardian := range []bool{false, true} {
		x, ok := b.InitialAttributes(2, 5, 0, bonus, 25, guardian)
		if !ok || x.Rank != 1 || x.Allocation[4] != 25 || x.Attributes[4] != 231 || x.Attributes[1] != 196 || guardian && x.Attributes[0] != -14 || !guardian && x.Attributes[0] != 0 {
			t.Fatal(x)
		}
	}
	e := Enemies{TalkIndex: map[int32]int{1: 0}, Talks: [][26]int32{{1: 3, 2: 3, 6: 99, 7: 88, 11: 1, 16: -1, 21: 2}}}
	lines := e.Lines(1, 3, func(id int32, i int) int32 {
		if id == 88 {
			return -1
		}
		return 0
	}, Messages{1: "台词"})
	if len(lines) != 1 || lines[0] != (EnemyLine{"台词", 0, 2}) {
		t.Fatal(lines)
	}
}
