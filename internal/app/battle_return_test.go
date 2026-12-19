package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"io"
	"testing"
	"time"
)

func TestBattleReturnAndRejoin(t *testing.T) {
	s, clients := visibilityServer(t)
	now := time.Unix(400, 0)
	p, q := s.links[0], s.links[1]
	s.slots = []int{1}
	s.itemRoll = func(lo, hi int) int { return lo }
	v, u := s.observer(p), s.observer(q)
	s.cfg.data.Maps[resource.Location{Floor: 1}].Name = "test"
	s.cfg.data.Skills = &resource.Skills{JobIndex: map[int32]int{0: 0}, SkillIndex: map[int32]int{8: 0, 9: 1}, Skills: []resource.Skill{{Fields: [18]int32{8, 2: 1}}, {Fields: [18]int32{9, 2: 3, 3: 1}}}}
	u.login.Skills = []character.Skill{{ID: 8}, {ID: 9}}
	u.battleReturn = 3
	route := router{handlers: map[string]handler{"battle_command": s.receiveBattleCommand}}
	send := func() string {
		t.Helper()
		status, reply := route.route(q.entry, q.owner, []byte("eL \n"), now)
		if status != handled {
			t.Fatal(status)
		}
		return string(reply)
	}
	read := func(want string) {
		t.Helper()
		s.sendSelection(q, []byte("end\n"))
		want += "end\n"
		buf := make([]byte, len(want))
		if _, err := io.ReadFull(clients[1], buf); err != nil || string(buf) != want {
			t.Fatalf("got %q want %q err %v", buf, want, err)
		}
	}
	before := func(event int32) string {
		record, err := s.playerRecord(u)
		if err != nil {
			t.Fatal(err)
		}
		visible, err := s.visiblePlayers(q.recipient)
		if err != nil {
			t.Fatal(err)
		}
		return textPacket("nsY", record) + visible + "TeD test \n" + u.parameterPacket(event, -1)
	}
	expected := before(42)
	u.battleLevelUp = true
	if send() != "MTg 0 0 \n" || send() != "" || u.battleReturn != 0 {
		t.Fatal("return")
	}
	read(expected + u.injuryNotice() + u.parameterPacket(47, 1))
	h, code := s.prepareEncounter(p, now)
	if code != 0 {
		t.Fatal(code)
	}
	b, _ := s.world.Battle(h)
	b.Resource = 10
	v.walk.members[0], u.walk.follower = q.entry.ID, true
	u.battleReturn = 1
	expected = before(40)
	if send() != "" || !u.walk.battle || u.battle != h || b.Roster[0][1].Actor.State != 5 {
		t.Fatal("rejoin")
	}
	read(expected + "dAgg 1 a \nLYIm P|1|40|2 \n" + u.injuryNotice())
	if send() != "" || u.battle != h {
		t.Fatal("duplicate return")
	}
	read("")
	if !s.releaseBattle(h) {
		t.Fatal("release")
	}
}
