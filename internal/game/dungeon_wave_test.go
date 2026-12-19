package game

import (
	"testing"

	"github.com/dsc1025/cg-server/internal/resource"
)

func TestDungeonWaveRejectsReusedEncounter(t *testing.T) {
	loc := resource.Location{Group: 1, Floor: 3}
	d := &resource.Data{Dungeons: resource.NewActiveDungeons(1), Maps: resource.Maps{}, Encounters: []resource.Encounter{{7, 1, 1, 3, 10: 1}}}
	k := resource.DungeonKey{Config: 7, Sequence: 1}
	d.Dungeons.Publish(k, resource.DungeonRows{})
	d.Maps[loc] = &resource.Map{DungeonID: 7, Sequence: 1}
	b := BattleRuntime{Type: 1}
	b.setNextWave(d, 0)
	d.Dungeons.Release(k)
	k.Sequence++
	d.Dungeons.Publish(k, resource.DungeonRows{})
	d.Maps[loc] = &resource.Map{DungeonID: 7, Sequence: 2}
	d.Encounters[0][1] = 2
	if _, status := b.NextFormation(d); status != 0 || b.nextWaveMap != nil {
		t.Fatal("stale wave", status)
	}
}
