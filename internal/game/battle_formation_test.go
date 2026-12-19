package game

import (
	"testing"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
)

func TestBattleFormationWaves(t *testing.T) {
	var draws [][2]int
	b, d, l := orderFixture(t, func(lo, hi int) int { draws = append(draws, [2]int{lo, hi}); return lo })
	loc := resource.Location{Floor: 2}
	d.Maps = resource.Maps{loc: {Width: 2, Height: 2, EncounterLevel: 55, Encounters: []uint16{0, 0, 0, 0}}}
	at := resource.Point{Location: loc}
	var group resource.EnemyGroup
	for i := range group.Enemies {
		group.Enemies[i] = -1
	}
	group.Enemies[0] = 0
	group.Names[1] = "4,2,3,0,1,5,6,7,8,9"
	group.Fields[0], group.Fields[1], group.Fields[2], group.Fields[13] = 42, 900, -1, 1
	d.Enemies = &resource.Enemies{Groups: []resource.EnemyGroup{group}, Enemies: make([]resource.Enemy, 1), Bases: make([]resource.EnemyBase, 1)}
	d.Enemies.Enemies[0].Fields[5] = 1
	rec := resource.Encounter{0: 100, 10: 1, 12: 611, 13: 100, 14: 42, 24: 1, 34: 30, 35: 3}
	next := rec
	next[0], next[12], next[34], next[35] = 611, -1, 80, 9
	d.Encounters = []resource.Encounter{rec, next}
	f, c := b.FirstFormation(d, at, EncounterRequest{})
	if c != 1 || f.Available {
		t.Fatal("missing required item", c, f)
	}
	l.Items = []*character.Item{{Fields: [79]int32{900}}}
	f, c = b.FirstFormation(d, at, EncounterRequest{Kind: 1, IDs: []int32{100}, ScaleToMap: true, Location: loc, Marker: 12})
	if c != 4 || f.Count != 1 || f.Level != 66 || f.LevelRange != 6 || b.NextWave != 1 || b.Markers[0] != 12 {
		t.Fatal(c, f)
	}
	draws = nil
	f, status := b.NextFormation(d)
	if status != 1 || f.Level != 66 || f.LevelRange != 6 || b.NextWave != -1 || f.Positions[0] != 4 || len(draws) < 2 || draws[len(draws)-1] != [2]int{0, 2} {
		t.Fatal(f, status, draws)
	}
	if _, status = b.NextFormation(d); status != -1 {
		t.Fatal(status)
	}
	b.NextWave = 5
	if _, status = b.NextFormation(d); status != 0 || b.NextWave != 0 {
		t.Fatal(status)
	}
	d.Enemies.Enemies[0].Fields[41] = 1
	f, c = b.FirstFormation(d, at, EncounterRequest{Kind: 3})
	if c != 5 || f.Level != 36 || f.LevelRange != 3 || b.EnemyLevel != 0 || b.EnemyLevelRange != 9 {
		t.Fatal(f, c, b.EnemyLevelRange)
	}
	f, c = b.FirstFormation(d, at, EncounterRequest{Kind: 4, Selector: 4, ID: 611, Level: 45, LevelRange: 4})
	if c != 5 || f.Level != 45 || f.LevelRange != 4 {
		t.Fatal(f, c)
	}
}
