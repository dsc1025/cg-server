package app

import (
	"bufio"
	"strings"
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/resource"
	"github.com/dsc1025/cg-server/internal/storage"
)

func TestM4PartyBattleReload(t *testing.T) {
	s, clients := visibilityServer(t)
	setupBattleWaves(s)
	s.luckRoll = func() uint32 { return 0xffffffff }
	attacking := false
	s.itemRoll = func(lo, hi int) int {
		if attacking {
			return hi
		}
		return lo
	}
	s.saves.table = s.table
	d := s.cfg.data
	d.Skills = &resource.Skills{}
	d.Crafting = &resource.Crafting{}
	d.Encounters[0][12] = -1
	d.Enemies.Enemies[0].Fields[7], d.Enemies.Enemies[0].Fields[8] = 100, 0
	m := d.Maps[resource.Location{Floor: 1}]
	m.Extension = []byte{1}
	m.Tiles, m.Objects, m.Collision = make([]uint16, 10000), make([]uint16, 10000), make([]uint16, 10000)
	m.EncounterLevel = 4
	s.cfg.messages = map[int32]string{1385: "cancel", 1386: "done", 1387: "failed", 498: "join %s", 499: "joined"}
	p, q := s.links[0], s.links[1]
	v, u := s.observer(p), s.observer(q)
	now := time.Unix(1790000000, 0)
	for i, w := range []*player{v, u} {
		a := &w.login.State
		a.Str, a.Quick = 10000, 10000
		a.ItemLimit, a.Gold, a.Level, a.DefaultPet, a.HP = 28, 100, 10, -1, 100
		a.Dir, a.DataFlags1 = int32(2+4*i), 0x88
		w.login.Pets = map[int]*character.Pet{}
		if !s.world.EditAssets(w.presence, &w.login, func(l *character.Login) bool {
			l.Items = make([]*character.Item, 28)
			l.Items[8+i] = &character.Item{Fields: [79]int32{0: 123, 3: 30, 9: 1, 10: 1, 63: 1}}
			return true
		}) {
			t.Fatal("inventory")
		}
	}
	q.recipient.X, u.login.State.X = 41, 41
	if !s.world.Objects.Move(u.presence.Object, cell(q)) {
		t.Fatal("move")
	}
	r := router{handlers: map[string]handler{"trade_targets": s.receiveTrade, "party": s.receiveParty, "chat": s.receiveChat, "battle_command": s.receiveBattleCommand}}
	send := func(i int, line string) {
		t.Helper()
		peer := s.links[i]
		status, out := r.route(peer.entry, peer.owner, []byte(line), now)
		if status != handled {
			t.Fatal(line, status)
		}
		if len(out) > 0 {
			s.sendSelection(peer, out)
		}
	}
	read := func(i int) string {
		t.Helper()
		s.sendSelection(s.links[i], []byte("end\n"))
		reader := bufio.NewReader(clients[i])
		var out strings.Builder
		for {
			line, err := reader.ReadString('\n')
			if err != nil {
				t.Fatal(err)
			}
			if line == "end\n" {
				return out.String()
			}
			out.WriteString(line)
		}
	}
	send(0, "ixH \n")
	send(0, Numbers("QeuC", 0))
	send(0, "aiAb   "+protocol.Number(30)+" \n")
	send(1, "aiAb   "+protocol.Number(5)+" \n")
	send(0, Numbers("OU", 1))
	send(1, Numbers("OU", 1))
	for i, w := range []*player{v, u} {
		gold := []int32{75, 125}[i]
		if got := read(i); w.login.State.Gold != gold || !strings.HasSuffix(got, maskedNumbers("aPc", 0x8000000, gold)+textPacket("Zd", "done")+Numbers("We", 2)) {
			t.Fatal("trade", i, got)
		}
	}
	send(1, Numbers("zn", 41, 30, 1))
	if !u.walk.follower || v.walk.members[0] != q.entry.ID {
		t.Fatal("party", read(1))
	}
	read(0)
	read(1)
	d.NPCs = []resource.NPC{{Type: 9, Name: "守卫", Argument: "2|0,2,45,34|123|-1|||||1|100||||||||||1|||9", Fields: [22]int32{6: 1, 7: 41, 8: 30, 9: 41, 10: 30, 18: 11000, 20: 1}}}
	if s.world.SpawnNPCs(now, false, game.NPCFactory{}) != 1 {
		t.Fatal("spawn")
	}
	chat := func(text string) { send(0, "uSr "+protocol.Number(40)+" "+protocol.Number(30)+" P|"+text+" 0 3 1 \n") }
	chat("go")
	h := v.battle
	b, ok := s.world.Battle(h)
	if !ok || u.battle != h || len(v.presence.Items) != 0 || len(u.presence.Items) != 0 {
		t.Fatal("entry", ok, read(0), read(1))
	}
	tick := func() {
		t.Helper()
		now = now.Add(time.Second)
		if err := s.tickBattles(game.Tick{Wall: now, Game: now}); err != nil {
			t.Fatal(err)
		}
	}
	tick()
	if b.Phase != 2 {
		t.Fatal("init", b.Phase)
	}
	chat("hit")
	attacking = true
	for i := range 2 {
		send(i, "Rg H|A \n")
		send(i, "Rg N \n")
	}
	tick()
	if b.Phase != 3 || b.Winner != 0 {
		t.Fatal("turn", b.Phase, b.Round, b.Winner, read(0), read(1))
	}
	tick()
	if _, live := s.world.Battle(h); live {
		t.Fatal("release")
	}
	for i := range 2 {
		send(i, "eL \n")
		send(i, "eL \n")
	}
	for i, w := range []*player{v, u} {
		got := strings.Split(strings.TrimSuffix(read(i), "\n"), "\n")
		want := m4Packets(i)
		for k, line := range got {
			if k >= len(want) {
				t.Fatalf("extra %d %d %.100q", i, k, line)
			}
			if line != want[k]+" " {
				t.Fatalf("player %d packet %d got %d %.140q want %d %.140q", i, k, len(line), line, len(want[k])+1, want[k]+" ")
			}
		}
		if len(got) != len(want) {
			t.Fatal(i, len(got), len(want))
		}
		a := &w.login.State
		if w.walk.battle || w.battleReturn != 0 || a.Floor != 2 || a.DungeonClears[0] != -1 || a.Gold != []int32{75, 125}[i] {
			t.Fatal("return", i, a.Floor, a.DungeonClears, a.Gold)
		}
		loaded := reloadExchange(t, w)
		if loaded.State.Gold != a.Gold || loaded.State.Exp != a.Exp || loaded.State.Floor != 2 || loaded.State.X != 45 || loaded.State.Y != 34 || loaded.State.DungeonClears != a.DungeonClears {
			t.Fatal("reload", i)
		}
		for j, item := range loaded.Items {
			if item != nil {
				t.Fatal(i, j)
			}
		}
	}
	if strings.Contains(read(3), "\\Shit") {
		t.Fatal("battle chat leaked")
	}
	s.saves.queue = testOrdered(t, 3)
	s.saves.leaving = s.removePlayer
	s.saves.returned = s.returnToSelection
	d.Travel.Points = resource.LoginPoints{-1: {{0, 2, 45, 34}}}
	for i, w := range []*player{v, u} {
		peer := s.links[i]
		e := peer.entry
		w.position = positionRules{data: d, roll: s.itemRoll}
		w.limits = storage.Limits{Skills: 15, Bag: 28, BankItems: 20, BankPets: 5}
		db := &entryStore{locked: w.lock}
		s.saves.db = db
		if !s.logout(e.ID, peer.owner) {
			t.Fatal("logout", i)
		}
		drainUntil(t, s.saves.queue, func() bool { return len(s.saves.queue.pending) == 0 })
		if db.saves != 1 || !e.Select(1) {
			t.Fatal("select", i, db.saves)
		}
		selected := storage.Selected{Lock: w.lock, Bundle: db.data, Limits: w.limits}
		if !s.enter(peer, selected, [2]int32{}) {
			t.Fatal("enter", i)
		}
		next := s.observer(peer)
		if next == nil || next == w || next.walk.battle || len(next.presence.Items) != 0 {
			t.Fatal("presence", i)
		}
		a := next.login.State
		if a.Gold != []int32{75, 125}[i] || a.Exp != w.login.State.Exp || a.Floor != 2 || a.X != 45 || a.Y != 34 || a.DungeonClears != w.login.State.DungeonClears {
			t.Fatal("reentry", i, a.Gold, a.Exp, a.Floor, a.X, a.Y)
		}
	}
}

func m4Packets(i int) []string {
	const a = "1|0|45|34|2|0|10|0|a|\\\\z\\\\z|0|0|0||0|0|0"
	const b = "1|1|45|34|6|0|10|0|b|\\\\z\\\\z|0|0|0||0|0|0"
	const j = "1|9|40|30|0|0|0|0|j|\\\\z\\\\z|0|0|0||0|0|0"
	const team = "TNT 0|100|520|0|420|1|100|520|0|420|"
	const talk = "zdr 0 P|a:\\Sgo 0 1"
	lines := []string{"dAgg 6 0", "rU 8|||||||||||||", talk}
	if i == 1 {
		lines = []string{talk, "dAgg 6 0", "rU 9|||||||||||||"}
	}
	p := "LYIm P|" + []string{"0", "1"}[i] + "|88|0|0|0|FFFFFFFF"
	lines = append(lines, p,
		"LYIm C|0|0|a|0|0|A|64|208|0|1A4|405|0|FFFFFFFF|1|b|0|0|A|64|208|0|1A4|405|0|FFFFFFFF|A||18E16|0|3|12|12|13|13|1|0|FFFFFFFF|",
		"LYIm A|400|0|", "zdr 0 P|a:\\Shit 0 1", "LYIm A|400|0|", "LYIm A|401|0|", "LYIm A|401|0|", "LYIm A|403|0|",
		"LYIm M|SKL|s1C84|f0|i49|l1E|pFFFFFFFF|a0|a1|dA|61|2FF|FF|END|", p, "LYIm C|20", "LYIm A|0|1|", "uSB b")
	if i == 1 {
		lines = append(lines, "uSB 0")
	}
	empty := "|" + strings.Repeat(",", 728)
	lines = append(lines, "wiB 9", "OaHi 0 0", "NI 0|40|30|41|2|1,b|41|30|50|6", "GmNM 0 2 1C 1C J y 0 0 1 0 0 1", "TeD ",
		"nsY "+[]string{j, j + "\t" + a}[i], "nsY "+[]string{a, b}[i], []string{"NI 0|45|34|51|2|0", "NI 1|45|34|51|6|0"}[i],
		"aBS 0 2 w l X M 0"+strings.Repeat(",0", 728)+empty+empty, "zzd 0 0 ")
	if i == 0 {
		lines = append(lines, "nsY "+b, "NI 1|45|34|51|6|0")
	}
	xp := []string{"58", "54"}[i]
	lines = append(lines, "aPc 288|"+xp+"|", "Gn -2|0|"+[]string{"W", "S"}[i]+",,,,|||,",
		"aPc 90wJ8|100|520|0|420|0|100|0|100|0|"+xp+"|240|60|240|80|0|0|0|0|0|0|", "UU 5Rm|0|0|0|", "QBt J y "+[]string{"2", "6"}[i], "nsY "+a)
	if i == 0 {
		lines = append(lines, "nsY "+j+"\t"+b, "TeD ")
	}
	lines = append(lines, "NI 0|45|34|40|2|-1", "NI 0|45|34|45|2|0", team)
	if i == 0 {
		lines = append(lines, "MTg 0 0")
	}
	lines = append(lines, "nsY "+b)
	if i == 1 {
		lines = append(lines, "nsY "+j+"\t"+a, "TeD ")
	}
	lines = append(lines, "NI 1|45|34|40|6|-1", "NI 1|45|34|45|6|0", team)
	if i == 1 {
		lines = append(lines, "MTg 0 0")
	}
	return lines
}
