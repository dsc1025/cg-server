package app

import (
	"bufio"
	"strings"
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/resource"
	"github.com/dsc1025/cg-server/internal/session"
)

func TestWalkEncounterRoute(t *testing.T) {
	s, clients := visibilityServer(t)
	m := s.cfg.data.FindMap(resource.Location{Floor: 1})
	m.Extension = []byte{1}
	m.Collision = make([]uint16, 10000)
	m.Tiles = make([]uint16, 10000)
	m.Objects = make([]uint16, 10000)
	setupBattleWaves(s)
	s.cfg.data.Encounters[0][8], s.cfg.data.Encounters[0][9] = 25, 40
	p := s.links[0]
	v := s.observer(p)
	v.trial = 8
	v.walk = walkState{sequence: 256, speed: 100}
	r := gameplayRouter(s)
	now := time.Unix(100, 0)
	line := func(x int32) []byte {
		return []byte("zA " + protocol.Number(x) + " " + protocol.Number(30) + " cc " + protocol.Number(256) + " \n")
	}
	early := session.NewTable(6, "", 5).Attach("peer", 0, false)
	if status, reply := r.route(early, p.owner, line(40), now); status != handled || len(reply) != 0 {
		t.Fatal("phase")
	}
	if status, _ := r.route(p.entry, p.owner, []byte("zA\n"), now); status != handled || v.login.State.X != 40 {
		t.Fatal("short packet")
	}
	roll := 2500
	s.itemRoll = func(lo, hi int) int {
		if lo == 0 && hi == 9999 {
			return roll
		}
		return lo
	}
	step := func(x int32) {
		t.Helper()
		if status, _ := r.route(p.entry, p.owner, line(x), now); status != handled || v.login.State.X != x+1 {
			t.Fatal(status, v.login.State.X)
		}
	}
	step(40)
	if v.walk.battle || v.area.Previous != 25 || v.area.Transition != 1 {
		t.Fatal("threshold", v.area)
	}
	roll = 2499
	v.login.State.OtherFlags |= 24
	step(41)
	if v.walk.battle || v.login.State.OtherFlags&24 != 8 {
		t.Fatal("disabled")
	}
	v.login.State.OtherFlags &^= 8
	h, ok := s.world.Objects.Add(game.Object{Fields: [12]int32{0: 4, 3: 43, 4: 30, 5: 1}})
	if !ok {
		t.Fatal("exit")
	}
	step(42)
	if v.walk.battle || !s.world.Objects.Remove(h) {
		t.Fatal("exit encounter")
	}
	step(43)
	b, ok := s.world.Battle(v.battle)
	if !ok || b.AtPosition(10) == nil || !v.walk.battle || v.walk.commands != "" || v.area.Transition != 1 {
		t.Fatal("encounter", v.area, v.walk)
	}
	s.sendSelection(p, []byte("end\n"))
	clients[0].SetReadDeadline(time.Now().Add(2 * time.Second))
	reader := bufio.NewReader(clients[0])
	var wire strings.Builder
	for {
		packet, err := reader.ReadString('\n')
		if err != nil {
			t.Fatal(err)
		}
		if packet == "end\n" {
			break
		}
		wire.WriteString(packet)
	}
	if strings.Count(wire.String(), "dAgg ") != 1 || !strings.Contains(wire.String(), Numbers("OaHi", 25, 40)) {
		t.Fatal(wire.String())
	}
}

func TestWalkLinkedCompanion(t *testing.T) {
	s, v, send := gmFixture(t)
	if got := send("[followchar b]"); !strings.HasPrefix(got, "Zd ") {
		t.Fatal(got)
	}
	q := s.links[1]
	leader := s.observer(q)
	now := time.Unix(100, 0)
	s.walkPartyAt(q, leader, 2, now)
	if v.login.State.X != 52 || leader.login.State.X != 52 {
		t.Fatal("catch up", v.login.State.X)
	}
	s.walkPartyAt(q, leader, 2, now)
	s.walkPartyAt(q, leader, 2, now)
	if v.login.State.X != 53 || leader.login.State.X != 54 {
		t.Fatal("follow", v.login.State.X)
	}
}
