package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/network"
	"github.com/dsc1025/cg-server/internal/resource"
	"github.com/dsc1025/cg-server/internal/session"
	"io"
	"net"
	"slices"
	"testing"
	"time"
)

func visibilityServer(t *testing.T) (*server, []net.Conn) {
	return visibilityServerWithBattles(t, 1)
}
func visibilityServerWithBattles(t *testing.T, capacity int) (*server, []net.Conn) {
	s := &server{links: map[int]*link{}, table: session.NewTable(16, "", 1), saves: &persistence{players: map[session.ID]*player{}}}
	d := new(resource.Data)
	m := &resource.Map{Width: 100, Height: 100}
	d.Maps = resource.Maps{{Floor: 1}: m, {Floor: 2}: m}
	s.cfg.data = d
	var err error
	s.world, err = game.NewWorld(d, game.Capacity{Connections: 16, Pets: 1, NPCs: 4, Items: 4, Objects: 16, Battles: capacity})
	if err != nil {
		t.Fatal(err)
	}
	var clients []net.Conn
	for index, x := range []int32{40, 51, 52, 29, 28, 22, 21, 68, 69, 40, 41} {
		a, b := net.Pipe()
		b.SetDeadline(time.Now().Add(3 * time.Second))
		clients = append(clients, b)
		p := &link{peer: network.Open(a)}
		t.Cleanup(func() { b.Close(); p.peer.Close(); p.peer.Wait() })
		e := s.table.Attach("ip", 0, false)
		k := character.Key{Account: character.AccountID(string(rune('a' + index))), Registration: 1}
		if !e.BeginAuth(k.Account) || !s.table.Authenticated(e.ID, true) || !e.Select(1) || !s.table.Loaded(e.ID, k, true) {
			t.Fatal("session")
		}
		v := &player{world: s.world, displaySlot: -1}
		v.lock.Key = k
		f := int32(1)
		if index == 9 {
			f = 2
		}
		v.login.State = character.State{CDKey: string(k.Account), Name: string(k.Account), Registration: 1, WhichType: 1, X: x, Y: 30, Floor: f}
		var ok bool
		v.presence, ok = s.world.Enter(e.ID, k, &v.login)
		if !ok {
			t.Fatal("presence")
		}
		p.owner, p.entry = k, e
		p.recipient = game.Recipient{ID: e.ID, Scene: session.Scene{Floor: f}, X: x, Y: 30}
		s.links[index] = p
		s.slots = append(s.slots, index)
		s.saves.players[e.ID] = v
	}
	s.links[10].entry.Closing = true
	return s, clients
}

type shortOutputConn struct{ net.Conn }

func (c shortOutputConn) Write(b []byte) (int, error) { return c.Conn.Write(b[:min(2, len(b))]) }

func TestFinalBatchShortWrite(t *testing.T) {
	a, b := net.Pipe()
	peer := network.Open(shortOutputConn{a})
	defer func() { b.Close(); peer.Close(); peer.Wait() }()
	b.SetDeadline(time.Now().Add(3 * time.Second))
	s := &server{table: session.NewTable(6, "", 1)}
	p := &link{entry: s.table.Attach("ip", 0, false), peer: peer, eof: true}
	if !p.batch.Remove(7) || !p.batch.Motion("step") || !s.advance(p, time.Unix(1, 0)) {
		t.Fatal("pending batch dropped")
	}
	if !s.advance(p, time.Unix(1, 0)) {
		t.Fatal("closed during write")
	}
	want := textPacket("NI", "step") + Numbers("uSB", 7)
	buf := make([]byte, len(want))
	if _, err := io.ReadFull(b, buf); err != nil || string(buf) != want {
		t.Fatal(string(buf), err)
	}
	deadline := time.Now().Add(time.Second)
	for s.advance(p, time.Unix(1, 0)) {
		if time.Now().After(deadline) {
			t.Fatal("output did not drain")
		}
		time.Sleep(time.Millisecond)
	}
}

func TestWorldVisibility(t *testing.T) {
	s, clients := visibilityServer(t)
	p := s.links[0]
	for _, tc := range []struct {
		remove bool
		want   []int
	}{{false, []int{0, 1, 3}}, {true, []int{1, 2, 3, 4, 5, 7}}} {
		var got []int
		s.viewers(p.recipient, tc.remove, func(q *link, _ *player) { got = append(got, q.entry.ID.Slot) })
		if !slices.Equal(got, tc.want) {
			t.Fatal(got)
		}
	}
	record := func(slot int) string {
		r, e := s.playerRecord(s.observer(s.links[slot]))
		if e != nil {
			t.Fatal(e)
		}
		return r
	}
	if out, e := s.visiblePlayers(p.recipient); e != nil || out != textPacket("nsY", record(3)+"\t"+record(1)) {
		t.Fatal(out, e)
	}
	read := func(i int, want string) {
		t.Helper()
		buf := make([]byte, len(want))
		if _, err := io.ReadFull(clients[i], buf); err != nil || string(buf) != want {
			t.Fatal(i, string(buf), want, err)
		}
	}
	v := s.observer(p)
	for _, x := range []int32{41, 40} {
		if x == 41 {
			s.links[3].batch.Motion("last")
		}
		before := p.recipient
		if !s.world.Objects.Move(v.presence.Object, game.Cell{Floor: 1, X: x, Y: 30}) {
			t.Fatal("move")
		}
		p.recipient.X = x
		v.login.State.X = x
		if err := s.visibilityChange(p, before); err != nil {
			t.Fatal(err)
		}
		enter, leave := 2, 3
		if x == 40 {
			enter, leave = leave, enter
		}
		read(0, Numbers("uSB", int32(leave))+textPacket("nsY", record(enter)))
		read(enter, textPacket("nsY", record(0)))
		if x == 41 {
			read(leave, textPacket("NI", "last"))
		}
		read(leave, Numbers("uSB", 0))
	}
	s.removePlayer(p.entry.ID, v)
	for _, slot := range []int{1, 2, 3, 4, 5, 7} {
		read(slot, Numbers("uSB", 0))
	}
	for _, slot := range []int{6, 8, 9, 10} {
		if s.links[slot].peer.Pending() != 0 {
			t.Fatal("unexpected recipient", slot)
		}
	}
}
