package app

import (
	"strings"
	"testing"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
)

func TestGMPutPet(t *testing.T) {
	s, v, send := gmAssetFixture(t)
	if !s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool {
		l.Pets = map[int]*character.Pet{1: {Fields: [73]int32{0: 3, 56: 2}}}
		return true
	}) {
		t.Fatal("setup")
	}
	for arg, reason := range map[string]string{"5": "invalid pet slot", "0": "empty pet slot", "1": "pet drop rejected", "1 x": "invalid pet slot"} {
		if got := send("[putpet " + arg + "]"); got != textPacket("Zd", "GM command failed: "+reason+".") {
			t.Fatal(arg, got)
		}
	}
	pet := v.login.Pets[1]
	pet.Fields[56] = 0
	v.petEat[1] = 120
	if got := send("[putpet 1]"); !strings.HasSuffix(got, textPacket("Zd", "GM command completed.")) || v.login.Pets[1] != nil || v.petEat[1] != 0 {
		t.Fatal(got)
	}
}

func TestGMUseTech(t *testing.T) {
	s, v, send := gmFixture(t)
	l := &v.login
	s.cfg.data.Skills = &resource.Skills{
		JobIndex: map[int32]int{l.State.MainJob: 0}, SkillIndex: map[int32]int{1009: 0}, TechIndex: map[int32]int{42: 0},
		Skills: []resource.Skill{{Fields: [18]int32{0: 1009, 3: 10}}},
		Techs:  []resource.Tech{{Text: [3]string{1: "TECH_Rider"}, Fields: [12]int32{0: 42, 2: 1009, 3: 5}}},
	}
	l.Skills = []character.Skill{{ID: 1009, Level: 5, Techs: []int32{42}}}
	v.walk.riding = true
	for _, arg := range []string{"0", "0 0 x", "-1 0"} {
		if got := send("[usetech " + arg + "]"); got != textPacket("Zd", "GM command failed: invalid skill or technique index.") {
			t.Fatal(got)
		}
	}
	if send("[usetech 0 1]") != textPacket("Zd", "GM command failed: skill rejected.") || !v.walk.riding {
		t.Fatal("invalid index")
	}
	if got := send("[usetech 0 0]"); !strings.HasSuffix(got, textPacket("Zd", "GM command completed.")) || v.walk.riding {
		t.Fatal(got)
	}
}
