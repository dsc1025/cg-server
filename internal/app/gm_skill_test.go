package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/network"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/resource"
	"io"
	"net"
	"strings"
	"testing"
	"time"
)

func TestGMSkills(t *testing.T) {
	s, v, send := gmFixture(t)
	l := &v.login
	l.Skills = make([]character.Skill, 15)
	for i := range l.Skills {
		l.Skills[i] = character.Skill{ID: -1, Level: 1}
	}
	s.cfg.data.Skills = &resource.Skills{
		Jobs:       []resource.Job{{Names: [2]string{"test"}, Fields: [76]int32{1: 8}}},
		JobIndex:   map[int32]int{8: 0},
		Ancestry:   []resource.Ancestry{{Fields: [16]int32{0: 4, 2: 8}}},
		Skills:     []resource.Skill{{Name: "heal", Fields: [18]int32{0: 42, 3: 4}}},
		SkillIndex: map[int32]int{42: 0},
	}
	s.cfg.messages[1875] = "limit %d"
	if out := send("[setjob 8]"); !strings.HasPrefix(out, "jv 8 test ") || l.State.MainJob != 8 || l.State.JobAncestry != 4 || l.State.JobRank != 1 {
		t.Fatal(out)
	}
	send("[setjob 77]")
	send("[setskillslot 12]")
	send("[setskillslot 16]")
	if l.State.MainJob != 8 || l.State.HaveSkillLimit != 12 || send("[skillslot]") != gmChat("SkillSlot = 12", 4) {
		t.Fatal("job or slot limit")
	}
	send("[setskill 0 42]")
	send("[setskill 1 42]")
	send("[setskillexp 0 200]")
	send("[setskilllv 0 11]")
	for _, cmd := range []string{"[setskill 0 99]", "[setskillexp 0 -1]", "[setskillexp 0 2147483648]", "[setskilllv 15 1]", "[setallskilllv 11]"} {
		if out := send(cmd); !strings.HasPrefix(out, "Zd GM\\Scommand\\Sfailed") {
			t.Fatal(cmd, out)
		}
	}
	if l.Skills[0].ID != 42 || l.Skills[0].Level != 11 || l.Skills[0].Experience != 200 || l.Skills[1].Level != 1 {
		t.Fatal(l.Skills)
	}
	send("[setallskilllv 6]")
	send("[skillsort 0]")
	if l.Skills[0].Sequence != 2 || l.Skills[1].Sequence != 1 || l.Skills[1].Level != 6 || l.Skills[0].Experience != 200 ||
		!strings.Contains(send("[skillinfo]"), "heal") || !strings.Contains(send("[checkskilllv]"), "heal") {
		t.Fatal(l.Skills)
	}
	send("[delskill all]")
	for _, skill := range l.Skills {
		if skill.ID != -1 || skill.Level != 1 || skill.Experience != 0 || len(skill.Techs) != 0 {
			t.Fatal(skill)
		}
	}
}

func TestGMDuelUpdate(t *testing.T) {
	s, v, send := gmFixture(t)
	send("[dp -9]")
	if !strings.HasPrefix(send("[updatedp]"), "Zd GM\\Scommand\\Sfailed") {
		t.Fatal("missing upstream")
	}
	a, b := net.Pipe()
	peer := network.Open(a)
	t.Cleanup(func() { b.Close(); peer.Close(); peer.Wait() })
	b.SetDeadline(time.Now().Add(3 * time.Second))
	e := s.table.Attach("up", 0, true)
	s.links[e.ID.Slot] = &link{entry: e, peer: peer}
	s.upstream = &upstream{id: e.ID, ready: true}
	if out := send("[updatedp]"); out != textPacket("Zd", "Duel update queued for -9 points.") {
		t.Fatal(out)
	}
	want := "DBUpdateEntryInt db_duel a#1 0 10\\\\za 0 " + protocol.Number(int32(v.presence.Object.Number())) + " \n"
	buf := make([]byte, len(want))
	if _, err := io.ReadFull(b, buf); err != nil || string(buf) != want {
		t.Fatal(err, string(buf))
	}
}
