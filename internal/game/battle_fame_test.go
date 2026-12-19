package game

import (
	"github.com/dsc1025/cg-server/internal/config"
	"github.com/dsc1025/cg-server/internal/resource"
	"testing"
)

func TestBattleFameLimits(t *testing.T) {
	q, l := skillAttackFixture(t, 45, "AR:50")
	a := &q.Entry(1).Actor
	s := &l.State
	s.MainJob = 2
	for job, limit := range map[int32]int32{199: 160999, 200: 47999, 369: 47999, 370: 57999, 449: 57999, 450: 43999, 479: 43999, 480: 160999} {
		s.JobAncestry, s.Fame, s.FameGetValue = job, limit, 3
		q.changeFame(a, 10)
		if s.Fame != limit+10 || s.FameGetValue != 0 {
			t.Fatal(job, s.Fame, s.FameGetValue)
		}
		s.FameGetValue = 7
		q.changeFame(a, 10)
		if s.Fame != limit || s.FameGetValue != 7 {
			t.Fatal(job, s.Fame, s.FameGetValue)
		}
	}
	q.fame = ReadBattleRules(config.Primary{"minfame": "-3", "maxfame": "5"}).fame
	s.Fame = 0
	q.changeFame(a, -10)
	if s.Fame != -3 || s.FameGetValue != 7 {
		t.Fatal(s.Fame, s.FameGetValue)
	}
	q.changeFame(a, 10)
	if s.Fame != 5 || s.FameGetValue != 0 {
		t.Fatal(s.Fame, s.FameGetValue)
	}
}

func TestBattleKillFameOnce(t *testing.T) {
	q, l := skillAttackFixture(t, 4, "")
	q.data.Skills.JobIndex = map[int32]int{2: 0}
	q.data.Skills.Jobs = []resource.Job{{Fields: [76]int32{1: 1}}}
	s := &l.State
	s.MainJob, s.FameGetValue, s.Level = 2, 100, 26
	d := &q.Entry(2).Actor
	d.Enemy.Level, d.Enemy.HP, d.creditTag = 10, 0, 1
	q.killFame(&q.Entry(1).Actor, d, true)
	if s.Fame != 0 {
		t.Fatal(s.Fame)
	}
	var flags uint32
	for i := 0; i < 2; i++ {
		if !q.settleDeath(0, physicalHit{victim: 10}, &flags) || s.Fame != 60 || s.FameGetValue != 40 {
			t.Fatal(i, s.Fame, s.FameGetValue)
		}
	}
}

func TestBattleHealingFame(t *testing.T) {
	for _, mode := range []string{"self", "duel", "blocked", "dead", "wrongJob"} {
		q, l := skillAttackFixture(t, 45, "AR:50")
		s := &l.State
		s.MainJob, s.JobAncestry, s.FameGetValue, s.HP = 2, 60, 25, 50
		q.Entry(1).Actor.Commands[0].Target = 0
		var want int32
		switch mode {
		case "self":
			want = 10
		case "duel":
			q.Type = 2
		case "blocked":
			q.MagicFlags, q.MagicDuration = 16, 1
		case "dead":
			q.Entry(1).Actor.Commands[0].Target = 10
			q.Entry(2).Actor.Flags = 1
			q.Entry(2).Actor.Enemy.HP = 0
		case "wrongJob":
			s.JobAncestry = 70
		}
		if !q.healSkill(0) || s.Fame != want || s.FameGetValue != 25-want {
			t.Fatal(mode, s.Fame, s.FameGetValue)
		}
	}
}
