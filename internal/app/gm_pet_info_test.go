package app

import (
	"math"
	"strings"
	"testing"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
)

func TestGMPetInfoAndTechniques(t *testing.T) {
	s, v, send := gmAssetFixture(t)
	l := &v.login
	d := s.cfg.data
	d.Skills.TechIndex = map[int32]int{12: 0}
	d.Skills.Techs = []resource.Tech{{Text: [3]string{"火球"}}}
	l.Skills = []character.Skill{{Techs: []int32{99, 12}}}
	pet := &character.Pet{Text: [5]string{"龙"}, Fields: [73]int32{0: 3, 8: 4, 45: 1<<24 | 2<<18 | 3<<12 | 4<<6 | 5}, Skills: [10]int32{0: -1, 1: 12}, Sequences: [10]int32{0: 99, 1: 7, 9: 100}}
	if !s.world.EditAssets(v.presence, l, func(l *character.Login) bool {
		l.Pets = map[int]*character.Pet{0: pet}
		return true
	}) {
		t.Fatal("setup")
	}
	for _, cmd := range []string{"petexp 0 -1", "petexp 0 2147483648", "petexp 1 5", "petinfo 5", "petinfo 1", "techinfo 1", "setpettech 0 10 12", "setpettech 0 9 99", "setpettech 1 2 12"} {
		if got := send("[" + cmd + "]"); !strings.Contains(got, "failed") {
			t.Fatal(cmd, got)
		}
	}
	if pet.Fields[41] != 0 || pet.Skills[9] != 0 || pet.Sequences[9] != 100 {
		t.Fatal("invalid mutation")
	}
	if got := send("[techinfo]"); got != textPacket("Zd", "1 : 火球")+textPacket("Zd", "Techniques listed: 1.") {
		t.Fatal(got)
	}
	got := send("[petexp 0 1234]")
	summary, err := petSummary(l, 0, d, 130)
	if err != nil || pet.Fields[41] != 1234 || pet.Fields[8] != 4 || got != summary+textPacket("Zd", "Pet slot 0 experience set to 1234. ok") {
		t.Fatal(got, err)
	}
	got = send("[setpettech 0 9 12]")
	packet, err := petSkills(l, 0, d, s.itemRoll)
	if err != nil || pet.Skills[9] != 12 || pet.Sequences[9] != 8 || got != packet+textPacket("Zd", "GM command completed.") {
		t.Fatal(got, err)
	}
	pet.Sequences[1] = math.MaxInt32
	send("[setpettech 0 9 12]")
	if pet.Sequences[9] != math.MinInt32 {
		t.Fatal("wrap")
	}
	got = send("[petinfo]")
	if got != send("[petinfo 0]") || strings.Count(got, "Zd ") != 12 || !strings.Contains(got, textPacket("Zd", "AlVit:1 AlStr:2 AlTgh:3 AlQui:4 AlMgc:5")) || !strings.HasSuffix(got, textPacket("Zd", "Pet slot 0 listed.")) {
		t.Fatal(got)
	}
}
