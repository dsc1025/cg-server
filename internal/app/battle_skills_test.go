package app

import (
	"io"
	"strings"
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
)

func TestBattleSkillNotifications(t *testing.T) {
	s, clients := visibilityServer(t)
	p := s.links[0]
	v := s.observer(p)
	s.itemRoll = func(lo, hi int) int { return lo }
	h, ok := s.reserveBattle(p, 1, time.Unix(100, 0))
	if !ok || s.joinBattle(h, p, 0) != 0 {
		t.Fatal("join")
	}
	b, _ := s.world.Battle(h)
	var notices game.BattleNotices
	s.bindBattleSkills(h, b, &notices)
	l := &v.login
	l.State.MainJob, l.State.HaveSkillLimit = 0, 1
	l.Skills = []character.Skill{{ID: 9, Level: 2, Experience: 100}}
	s.cfg.data.Skills = &resource.Skills{
		JobIndex: map[int32]int{0: 0}, SkillIndex: map[int32]int{9: 0}, TechIndex: map[int32]int{100: 0},
		Skills:     []resource.Skill{{Name: "test", Fields: [18]int32{9, 3: 3}}},
		Techs:      []resource.Tech{{Fields: [12]int32{100, 2: 9, 3: 2}, Text: [3]string{"skill"}}},
		Experience: map[int32][]int32{0: {0, 100, 300}},
	}
	number := v.presence.Actor.Number()
	v.walk.riding, v.walk.remaining = true, 30
	if !notices.RidingTurn(number) || v.walk.remaining != 0 {
		t.Fatal("riding")
	}
	v.timers.Fever = 99
	if notices.SkillFever(number, 100) || v.timers.Fever != 0 {
		t.Fatal("expired")
	}
	if !notices.SkillUpdated(number, 0, true, false) || len(l.Skills[0].Techs) != 1 || l.Skills[0].Techs[0] != 100 {
		t.Fatal(l.Skills)
	}
	s.sendSelection(p, []byte("end\n"))
	var out strings.Builder
	for !strings.HasSuffix(out.String(), "end\n") && out.Len() < 2048 {
		var next [1]byte
		if _, err := io.ReadFull(clients[0], next[:]); err != nil {
			t.Fatal(err, out.String())
		}
		out.WriteByte(next[0])
	}
	if !strings.HasPrefix(out.String(), Numbers("MTg", 0, 0)+"cNE ") || strings.Count(out.String(), "Rspn ") != 2 {
		t.Fatal(out.String())
	}
}
