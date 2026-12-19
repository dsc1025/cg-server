package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/resource"
	"strings"
	"testing"
	"time"
)

func cardFixture(t *testing.T, handler string) (*server, *player, func(int32) (outcome, string)) {
	t.Helper()
	s := walkServer(t)
	s.cfg.data.Crafting = &resource.Crafting{}
	s.cfg.data.Skills = &resource.Skills{}
	s.cfg.messages = map[int32]string{1066: "start", 1067: "stop", 543: "reset"}
	p := s.links[0]
	v := s.observer(p)
	v.timers.MaxHours = 1
	if !s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool {
		l.State.Level, l.State.ItemLimit = 10, 28
		l.Items = make([]*character.Item, 28)
		l.Items[8] = &character.Item{
			Fields: [79]int32{0: 123, 3: 30, 6: 1, 9: 2, 10: 2, 13: 2, 63: 1, 65: 2},
			Text:   [13]string{7: handler},
		}
		return true
	}) {
		t.Fatal("card inventory")
	}
	return s, v, func(now int32) (outcome, string) {
		result, reply := s.receiveItem(request{entry: p.entry, now: time.Unix(int64(now), 0),
			fields: []string{"Ak", protocol.Number(40), protocol.Number(30), protocol.Number(8), protocol.Number(0)}})
		return result, string(reply)
	}
}

func TestTimecardActivation(t *testing.T) {
	for _, handler := range []string{"ITEM_useTimecard", "IuFT"} {
		_, v, use := cardFixture(t, handler)
		a := &v.login.State
		a.FeverHaveTime = 7200
		card := v.login.Items[8]
		h := v.presence.Items[0]
		result, out := use(100)
		if result != handled || !strings.HasSuffix(out, textPacket("Zd", "start")+Numbers("MTg", 3600, 1)) ||
			v.timers.Fever != 3700 || a.FeverHaveTime != 3600 || a.DataFlags1&256 == 0 || card.Fields[65] != 1 || card.Fields[9] != 2 {
			t.Fatal(handler, "start", out, v.timers, card.Fields)
		}
		result, out = use(150)
		if result != handled || out != textPacket("Zd", "stop")+Numbers("MTg", 3550, 0) ||
			v.timers.Fever != 0 || a.FeverHaveTime != 3550 || a.DataFlags1&256 != 0 || card.Fields[65] != 1 || v.login.Items[8] != card {
			t.Fatal(handler, "stop", out, v.timers)
		}
		result, out = use(200)
		if _, live := v.world.Item(h); live || result != handled || v.login.Items[8] != nil || v.timers.Fever != 3750 ||
			!strings.HasSuffix(out, textPacket("Zd", "start")+Numbers("MTg", 3550, 1)) {
			t.Fatal(handler, "last use", out, v.timers)
		}
	}
}

func TestTimecardAtDeadline(t *testing.T) {
	_, v, use := cardFixture(t, "IuFT")
	v.timers.Fever = 100
	v.login.State.FeverHaveTime = 50
	v.login.State.DataFlags1 |= 256
	result, out := use(100)
	if result != handled || !strings.HasPrefix(out, Numbers("MTg", 0, 0)+"rU ") || !strings.HasSuffix(out, textPacket("Zd", "start")) ||
		v.timers.Fever != 0 || v.login.State.FeverHaveTime != 0 || v.login.State.DataFlags1&256 != 0 || v.login.Items[8].Fields[65] != 1 {
		t.Fatal(out, v.timers)
	}
}

func TestTimecardExpiresDuringWork(t *testing.T) {
	s, v, use := cardFixture(t, "IuFT")
	l := &v.login
	l.State.FeverHaveTime, l.State.ForcePoint = 10, 20
	if result, _ := use(100); result != handled || !v.walk.extraCost || v.timers.Fever != 110 {
		t.Fatal("start timecard")
	}
	if !s.world.EditAssets(v.presence, l, func(l *character.Login) bool {
		l.Items[7] = &character.Item{Enabled: true, Fields: [79]int32{0: 0x24b9, 3: 22, 63: 1, 65: 5}}
		l.Items[9] = &character.Item{Fields: [79]int32{3: 30, 11: 1}}
		return true
	}) {
		t.Fatal("unidentified item")
	}
	l.Skills = []character.Skill{{ID: 201, Level: 1}}
	v.walk.riding = true
	s.cfg.data.Skills = &resource.Skills{
		JobIndex:   map[int32]int{0: 0},
		Jobs:       []resource.Job{{}},
		SkillIndex: map[int32]int{201: 0},
		Skills:     []resource.Skill{{Fields: [18]int32{3: 1, 16: -1}}},
	}
	s.itemRoll = func(lo, hi int) int { return lo }
	p := s.links[0]
	tech := &resource.Tech{Text: [3]string{1: "TECH_JudgeItem"}}
	status, reply := s.workSkill(request{entry: p.entry, now: time.Unix(110, 0)}, p, v, 0, 0, 9, tech, false)
	if status != handled || l.Items[9].Fields[63] != 1 || !v.walk.riding || v.walk.extraCost || v.timers.Fever != 0 ||
		l.State.DataFlags1&256 != 0 || strings.Count(string(reply), Numbers("MTg", 0, 0)) != 1 {
		t.Fatal(status, string(reply), v.timers)
	}
}

func TestResetCardActivation(t *testing.T) {
	for _, handler := range []string{"ITEM_useResetStatus", "IuCA"} {
		_, v, use := cardFixture(t, handler)
		a := &v.login.State
		a.LevelUpPoint, a.Vital, a.Str = 2, 199, 299
		card := v.login.Items[8]
		a.Penalty = 6
		if result, out := use(100); result != failed || out != "" || a.Vital != 199 || a.Str != 299 || a.LevelUpPoint != 2 || v.login.Items[8] != card || card.Fields[9] != 2 {
			t.Fatal(handler, "failed recalculation", result, out)
		}
		a.Penalty = 0
		result, out := use(101)
		if result != handled || a.Vital != 0 || a.Str != 0 || a.LevelUpPoint != 5 || card.Fields[9] != 1 || card.Fields[65] != 2 ||
			!strings.Contains(out, Numbers("kg", 5)+"rU ") || !strings.HasSuffix(out, itemNotice("reset")) {
			t.Fatal(handler, "reset", result, out)
		}
		if result, _ := use(102); result != handled || v.login.Items[8] != nil || a.LevelUpPoint != 5 {
			t.Fatal(handler, "last item")
		}
	}
}

func TestSkillExperienceCard(t *testing.T) {
	for _, handler := range []string{"IuSE", "ITEM_useSkillExpUp"} {
		s, v, use := cardFixture(t, handler)
		s.cfg.messages[1068], s.cfg.messages[2088], s.cfg.messages[2089] = "limit", "%s+%d", "%s up"
		s.cfg.data.Skills = &resource.Skills{
			JobIndex:   map[int32]int{0: 0},
			Jobs:       []resource.Job{{}},
			SkillIndex: map[int32]int{200: 0},
			Skills:     []resource.Skill{{Name: "work", Fields: [18]int32{0: 200, 3: 6, 12: 2}}},
			Experience: map[int32][]int32{0: {0, 10, 20, 30, 40, 50}},
		}
		l := &v.login
		l.State.HaveSkillLimit, l.State.JobRank, l.State.DuelPoint = 1, 1, 17
		l.Skills = []character.Skill{{ID: -1}}
		card := l.Items[8]
		card.Text[3] = "EX60"
		if result, out := use(100); result != handled || out != "" || card.Fields[9] != 2 {
			t.Fatal(handler, "unknown skill", out)
		}
		l.Skills[0] = character.Skill{ID: 200, Level: 6}
		if result, out := use(101); result != handled || out != textPacket("Zd", "limit") || card.Fields[9] != 2 {
			t.Fatal(handler, "limit", out)
		}
		l.Skills[0].Level = 4
		card.Text[3] = "EX" + strings.Repeat("1", 30)
		if result, out := use(102); result != failed || out != "" || card.Fields[9] != 2 || l.Skills[0].Experience != 0 {
			t.Fatal(handler, "invalid amount", out)
		}
		card.Text[3] = "EX60"
		result, out := use(103)
		bonus := maskedNumbers("aPc", 0x400, 2)
		if result != handled || l.Skills[0].Level != 5 || l.Skills[0].Experience != 60 || l.State.Power != 2 || l.State.Charm != 1 ||
			card.Fields[9] != 1 || !strings.HasPrefix(out, maskedNumbers("aPc", 0x200000, 1)+maskedNumbers("UU", 0x800, 17)+"Rspn ") ||
			!strings.Contains(out, textPacket("Zd", "work+60")+textPacket("Zd", "work up")+bonus+bonus+"rU ") {
			t.Fatal(handler, result, out, l.Skills[0])
		}
	}
}

func TestSkillCardSelection(t *testing.T) {
	s, v, use := cardFixture(t, "IuSE")
	s.cfg.data.Skills = &resource.Skills{
		JobIndex:   map[int32]int{0: 0},
		Jobs:       []resource.Job{{}},
		SkillIndex: map[int32]int{200: 0},
		Skills:     []resource.Skill{{Name: "work", Fields: [18]int32{0: 200, 3: 6}}},
	}
	s.cfg.messages[2088] = "%s+%d"
	l := &v.login
	l.Skills = []character.Skill{{ID: -1}, {ID: 200, Level: 6}, {ID: 200, Level: 2}}
	card := l.Items[8]
	card.Text[3] = "EX15"
	reject := func() {
		t.Helper()
		if result, out := use(100); result != failed || out != "" || l.Items[8] != card ||
			card.Fields[9] != 2 || l.Skills[2].Experience != 0 {
			t.Fatal(result, out)
		}
	}
	l.State.HaveSkillLimit = 4
	reject()
	l.State.HaveSkillLimit = 3
	s.itemRoll = nil
	reject()
	s.itemRoll = func(lo, hi int) int { return hi + 1 }
	reject()
	draws := 0
	s.itemRoll = func(lo, hi int) int {
		if lo != 0 || hi != 2 || draws >= 3 {
			t.Fatal(lo, hi, draws)
		}
		draws++
		return draws - 1
	}
	if result, out := use(101); result != handled || draws != 3 || !strings.Contains(out, "work+15") ||
		l.Skills[0].Experience != 0 || l.Skills[1].Experience != 0 || l.Skills[2].Experience != 15 || card.Fields[9] != 1 {
		t.Fatal(result, out, draws, l.Skills)
	}
}

func TestFameCardLimit(t *testing.T) {
	for _, handler := range []string{"IuFA", "ITEM_useFame"} {
		s, v, use := cardFixture(t, handler)
		s.cfg.messages[544] = "fame%d"
		v.login.State.Fame = 200998
		card := v.login.Items[8]
		card.Fields[46], card.Fields[47] = 5, 201000
		draws := 0
		s.itemRoll = func(lo, hi int) int {
			if lo != 5 || hi != 201000 {
				t.Fatal(lo, hi)
			}
			draws++
			if draws == 1 {
				return hi
			}
			return lo
		}
		if result, out := use(100); result != handled || !strings.HasSuffix(out, textPacket("Zd", "fame0")) || v.login.State.Fame != 200998 || card.Fields[9] != 1 {
			t.Fatal(handler, "oversized gain", out)
		}
		if result, out := use(101); result != handled || !strings.HasSuffix(out, textPacket("Zd", "fame5")) || v.login.State.Fame != 200999 || v.login.Items[8] != nil || draws != 2 {
			t.Fatal(handler, "clamped total", out)
		}
	}
}
