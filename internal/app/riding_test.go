package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/resource"
	"testing"
	"time"
)

func TestRidingOwnershipAndDismount(t *testing.T) {
	s, v, _ := cardFixture(t, "")
	p := s.links[0]
	l := &v.login
	d := s.cfg.data
	d.Growth.Rides = map[int32][2]int32{123: {110, 155}}
	d.Skills = &resource.Skills{
		JobIndex:   map[int32]int{l.State.MainJob: 0},
		SkillIndex: map[int32]int{1009: 0},
		TechIndex:  map[int32]int{42: 0},
		Skills:     []resource.Skill{{Fields: [18]int32{0: 1009, 3: 10}}},
		Techs:      []resource.Tech{{Text: [3]string{1: "TECH_Rider", 2: "CH:150"}, Fields: [12]int32{0: 42, 2: 1009, 3: 5, 8: 4}}},
	}
	l.Skills = []character.Skill{{ID: 1009, Level: 5, Techs: []int32{42}}}
	l.State.DefaultPet, l.State.ForcePoint = 0, 10
	v.displaySlot, v.timers.Fever = -1, 120
	pet := &character.Pet{Fields: [73]int32{0: 3, 1: 321, 2: 123, 56: 2, 70: 2}, Skills: [10]int32{40330}, Loyalty: 60}
	l.Pets = map[int]*character.Pet{0: pet}
	l.Items[7] = &character.Item{Fields: [79]int32{0: 0x24b9, 3: 22}, Enabled: true}
	q := request{entry: p.entry, now: time.Unix(100, 0), fields: []string{"sM", protocol.Number(0), protocol.Number(0)}}
	if result, out := s.receiveSkill(q); result != handled || string(out) != textPacket("Zd", "") || v.walk.riding || l.State.ForcePoint != 10 {
		t.Fatal("mail pet mounted")
	}
	pet.Fields[56] = 0
	if result, out := s.receiveSkill(q); result != handled || len(out) == 0 || !v.walk.riding || !v.walk.extraCost ||
		v.walk.speed != 130 || v.walk.remaining != 90 || l.State.ForcePoint != 6 {
		t.Fatal("mount", v.walk, l.State.ForcePoint)
	}
	q.fields = []string{"MIS", protocol.Number(l.State.X), protocol.Number(l.State.Y), protocol.Number(70)}
	want := v.parameterPacket(70, -1, -1, -1) + v.parameterPacket(45, 0) + maskedNumbers("UU", 0x40000, 100) + ridePetPacket(0, pet)
	if result, out := s.receiveParameter(q); result != handled || string(out) != want || v.walk.riding || v.walk.extraCost || v.walk.speed != 100 {
		t.Fatal("dismount", string(out), v.walk)
	}
	if result, out := s.receiveParameter(q); result != handled || len(out) != 0 || l.State.ForcePoint != 6 || l.Pets[0] != pet {
		t.Fatal("duplicate dismount")
	}
}
