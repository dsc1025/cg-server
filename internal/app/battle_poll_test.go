package app

import (
	"bufio"
	"io"
	"log"
	"strings"
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
)

func pollDuel(t *testing.T, s *server, start int) battleHandle {
	t.Helper()
	s.cfg.data.Skills = &resource.Skills{}
	s.itemRoll = func(lo, hi int) int { return lo }
	h, ok := s.reserveBattle(s.links[start], 2, time.Unix(200, 0))
	if !ok {
		t.Fatal("reserve")
	}
	for i := range 2 {
		p := s.links[start+i]
		if s.joinBattle(h, p, i) != 0 {
			t.Fatal("join")
		}
		l := &s.observer(p).login
		l.State.HP = 100
		l.State.DefaultPet = 0
		l.Status.Values[0] = 100
		l.Status.Values[4] = int32(100 - i*50)
	}
	return h
}

func TestBattleSceneRecipients(t *testing.T) {
	s, clients := visibilityServerWithBattles(t, 2)
	h := pollDuel(t, s, 0)
	if _, ok := s.watchBattle(s.links[2], h, time.Unix(200, 0)); !ok {
		t.Fatal("watch")
	}
	b, _ := s.world.Battle(h)
	l := &s.observer(s.links[0]).login
	l.Pets = map[int]*character.Pet{4: {}}
	l.State.DefaultPet = 4
	l.State.Name = strings.Repeat("灵", 9) + "|,\\\n"
	s.requestBattleCommands(h, b, 200)
	const scene = "LYIm C|0|0|灵灵灵灵灵灵灵灵灵\\\\z\\\\c\\\\y\\\\n|0|0|0|64|64|0|0|5|0|FFFFFFFF|A|b|0|0|0|64|64|0|0|5|0|FFFFFFFF| \n"
	for i, req := range []string{"0|90|0|0|0|FFFFFFFF", "A|90|0|0|0|FFFFFFFF", "14|1C|0"} {
		s.sendSelection(s.links[i], []byte("end\n"))
		reader := bufio.NewReader(clients[i])
		var got strings.Builder
		for {
			line, err := reader.ReadString('\n')
			if err != nil {
				t.Fatal(err)
			}
			if line == "end\n" {
				break
			}
			if strings.HasPrefix(line, "AU ") || strings.HasPrefix(line, "LYIm P|") || strings.HasPrefix(line, "LYIm C|") {
				got.WriteString(line)
			}
		}
		want := "LYIm P|" + req + " \n" + scene
		if i == 0 {
			want = "AU 4 1|" + strings.Repeat("0|", 18) + "5| \n" + want
		}
		if got.String() != want {
			t.Errorf("%d got %q want %q", i, got.String(), want)
		}
	}
}

func TestBattlePollWatcher(t *testing.T) {
	s, clients := visibilityServerWithBattles(t, 3)
	h := pollDuel(t, s, 0)
	b, _ := s.world.Battle(h)
	for side := range 2 {
		b.Roster[side][0].Actor.Player.State.DefaultPet = -1
	}
	watch, ok := s.watchBattle(s.links[2], h, time.Unix(200, 0))
	if !ok {
		t.Fatal("watch")
	}
	w, _ := s.world.Battle(watch)
	tick := func(sec int64) {
		t.Helper()
		if err := s.tickBattles(game.Tick{Wall: time.Unix(sec, 0)}); err != nil {
			t.Fatal(err)
		}
	}
	send := func(i int, cmd string) {
		s.receiveBattleCommand(request{entry: s.links[i].entry, fields: []string{"Rg", cmd}, now: time.Unix(201, 0)})
	}
	tick(200)
	if w.Phase != 8 {
		t.Fatal(w.Phase)
	}
	send(2, "N")
	if w.Roster[0][0].Actor.State != 3 {
		t.Fatal("watcher ack")
	}
	for i := range 2 {
		send(i, "G")
		if b.Roster[i][0].Actor.State != 2 {
			t.Fatal("missing secondary")
		}
		send(i, "N")
	}
	tick(201)
	if w.Phase != 9 || b.Round != 0 {
		t.Fatal("watcher barrier", w.Phase, b.Round)
	}
	tick(201)
	if b.Round != 0 {
		t.Fatal("same second replay")
	}
	tick(202)
	if b.Round != 1 || w.Phase != 8 {
		t.Fatal("turn", w.Phase, b.Round)
	}
	s.sendSelection(s.links[2], []byte("end\n"))
	reader := bufio.NewReader(clients[2])
	var got strings.Builder
	for {
		line, err := reader.ReadString('\n')
		if err != nil {
			t.Fatal(err)
		}
		if line == "end\n" {
			break
		}
		got.WriteString(line)
	}
	if strings.Count(got.String(), "LYIm P|14|1C|0 ") != 2 || !strings.Contains(got.String(), "LYIm M|bg|0|ACT|0|bg|a|ACT|A| ") || !strings.Contains(got.String(), "|405|0|FFFFFFFF|") {
		t.Fatal(got.String())
	}
	next, ok := s.watchBattle(s.links[3], h, time.Unix(203, 0))
	if !ok {
		t.Fatal("second observer")
	}
	tick(203)
	if !s.detachCombatant(s.links[3].entry.ID, s.observer(s.links[3])) || b.Watcher != watch || !s.observer(s.links[2]).walk.battle {
		t.Fatal("watcher chain")
	}
	if _, ok = s.world.Battle(next); ok {
		t.Fatal("departed watcher")
	}
}

func TestBattlePollTimeoutWinner(t *testing.T) {
	s, clients := visibilityServerWithBattles(t, 1)
	h := pollDuel(t, s, 0)
	b, _ := s.world.Battle(h)
	s.cfg.messages = map[int32]string{646: "timeout"}
	if err := s.tickBattles(game.Tick{Wall: time.Unix(200, 0)}); err != nil {
		t.Fatal(err)
	}
	s.receiveBattleCommand(request{entry: s.links[0].entry, fields: []string{"Rg", "G"}, now: time.Unix(201, 0)})
	if err := s.tickBattles(game.Tick{Wall: time.Unix(621, 0)}); err != nil {
		t.Fatal(err)
	}
	if b.Phase != 3 || b.Winner != 0 || b.Round != 1 || s.observer(s.links[1]).walk.battle {
		t.Fatal("timeout", b.Phase, b.Winner, b.Round)
	}
	for i, expected := range []string{"LYIm C|20 ", "Zd timeout \nLYIm BU "} {
		s.sendSelection(s.links[i], []byte("end\n"))
		reader := bufio.NewReader(clients[i])
		var got strings.Builder
		for {
			line, err := reader.ReadString('\n')
			if err != nil {
				t.Fatal(err)
			}
			if line == "end\n" {
				break
			}
			got.WriteString(line)
		}
		if !strings.Contains(got.String(), expected) {
			t.Fatal(got.String())
		}
	}
}

func TestFirstRoundDebugger(t *testing.T) {
	s, _ := visibilityServerWithBattles(t, 2)
	h := pollDuel(t, s, 0)
	var trace strings.Builder
	s.cfg.events.logger = log.New(&trace, "", 0)
	p := s.links[0]
	s.observer(p).login.State.Debugger = 1
	now := time.Unix(200, 0)
	if err := s.tickBattles(game.Tick{Wall: now}); err != nil {
		t.Fatal(err)
	}
	b, ok := s.world.Battle(h)
	if !ok || b.Phase != 2 || strings.Count(trace.String(), "menu=") != 1 || !strings.Contains(trace.String(), "menu=P|0|90|0|0|0|FFFFFFFF") {
		t.Fatal(trace.String())
	}
	s.receiveBattleCommand(request{entry: p.entry, fields: []string{"Rg", "G"}, now: now})
	if !strings.Contains(trace.String(), `op="G" state=3 ready=1`) {
		t.Fatal(trace.String())
	}
}

func TestBattlePollPackets(t *testing.T) {
	s, clients := visibilityServerWithBattles(t, 2)
	bad := pollDuel(t, s, 2)
	h := pollDuel(t, s, 0)
	b, _ := s.world.Battle(h)
	tick := func(sec int64) {
		t.Helper()
		if err := s.tickBattles(game.Tick{Wall: time.Unix(sec, 0)}); err != nil {
			t.Fatal(err)
		}
	}
	tick(200)
	if b.Phase != 2 || b.Round != 0 {
		t.Fatal("start", b.Phase, b.Round)
	}
	for i := range 4 {
		p := s.links[i]
		s.receiveBattleCommand(request{entry: p.entry, fields: []string{"Rg", "G"}, now: time.Unix(201, 0)})
	}
	broken, _ := s.world.Battle(bad)
	broken.Roster[0][0].Actor.Commands[0].Action = 99999
	tick(201)
	if _, ok := s.world.Battle(bad); ok || s.observer(s.links[2]).walk.battle {
		t.Fatal("failed battle still active", broken.Round, broken.Phase, broken.Roster[0][0].Actor.State, broken.Order)
	}
	if b.Round != 1 || b.Phase != 2 || b.Roster[0][0].Actor.State != 2 || b.Roster[0][0].Actor.Commands[0].Action != -1 {
		t.Fatal("next round", b.Round, b.Phase)
	}
	scene := "0|a|0|0|0|64|64|0|0|4|0|FFFFFFFF|A|b|0|0|0|64|64|0|0|4|0|FFFFFFFF|"
	first := "C|0|0|a|0|0|0|64|64|0|0|5|0|FFFFFFFF|A|b|0|0|0|64|64|0|0|5|0|FFFFFFFF|"
	for i, pos := range []string{"0", "A"} {
		s.sendSelection(s.links[i], []byte("end\n"))
		want := Numbers("MTg", 10800, 0) + maskedNumbers("aPc", 16, 0)
		req := "P|" + pos + "|90|0|0|0|FFFFFFFF"
		for _, msg := range []string{req, first, "A|0|0|", "A|1|0|", "A|401|0|", "M|bg|0|bg|a|", req, "C|0|" + scene, "A|0|1|"} {
			want += textPacket("LYIm", msg)
		}
		want += "end\n"
		buf := make([]byte, len(want))
		if _, err := io.ReadFull(clients[i], buf); err != nil || string(buf) != want {
			t.Fatalf("%v got %q want %q", err, buf, want)
		}
	}
	tick(621)
	if b.Round != 1 {
		t.Fatal("early timeout")
	}
	tick(622)
	if _, ok := s.world.Battle(h); ok || s.observer(s.links[0]).walk.battle || s.observer(s.links[1]).walk.battle {
		t.Fatal("timeout release")
	}
}
