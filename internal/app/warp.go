package app

import (
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/resource"
	"github.com/dsc1025/cg-server/internal/session"
	"time"
)

func (s *server) receiveWarp(q request) (outcome, []byte) {
	n := func(i int) int32 { return protocol.Integer(protocol.Field(q.fields, i)) }
	if n(1) != 10 && n(1) != 3 || len(q.fields) < 6 {
		return unmatched, nil
	}
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry {
		return handled, nil
	}
	if n(1) == 10 && p.recipient.Scene.Map == 3 {
		return unmatched, nil
	}
	s.verifyWalk(p, v, n(3), n(4))
	if n(1) == 10 {
		v.walk.commands = ""
	}
	c := cell(p)
	if d := n(5); d >= 0 && d < 8 {
		c.X += offsets[d][0]
		c.Y += offsets[d][1]
	}
	if n(1) == 3 {
		var success int32
		for _, h := range s.world.Objects.At(c) {
			if npc := s.world.NPC(h); npc != nil && npc.State.WhichType == 7 && npc.Enabled {
				if s.npcWarp(p, v, npc.Warp, q.now) {
					success = 1
				}
				break
			}
		}
		return handled, []byte(Numbers("EZ", n(2), success))
	}
	target, ok := s.cfg.data.Exit(point(c))
	for _, h := range s.world.Objects.At(c) {
		if o, found := s.world.Objects.Get(h); found && o.Fields[0] == 4 {
			target = point(game.Cell{Map: o.Fields[6], Floor: o.Fields[7], X: o.Fields[8], Y: o.Fields[9]})
			ok = true
			break
		}
	}
	var success int32
	if ok && s.warpParty(p, target, q.now) {
		success = 1
	}
	return handled, []byte(Numbers("EZ", n(2), success))
}
func (s *server) warpParty(p *link, to resource.Point, now time.Time) bool {
	return s.transferParty(p, to, now, nil)
}
func (s *server) transferParty(p *link, to resource.Point, now time.Time, commit func() bool) bool {
	return s.transferPlayers(p, to, now, true, commit)
}
func (s *server) transferPlayers(p *link, to resource.Point, now time.Time, party bool, commit func() bool) bool {
	return s.transferFromBattle(p, to, now, party, commit, battleHandle{})
}

func (s *server) transferFromBattle(p *link, to resource.Point, now time.Time, party bool, commit func() bool, battle battleHandle) bool {
	leader := s.observer(p)
	c := game.Cell{Map: int32(to.Group), Floor: int32(to.Floor), X: int32(to.X), Y: int32(to.Y)}
	if leader == nil || party && leader.walk.follower || point(c) != to || !s.contains(c) || s.world.HouseSaving(c) {
		return false
	}
	m := s.cfg.data.FindMap(to.Location)
	r, err := s.region([6]int32{c.Map, c.Floor, c.X - 13, c.Y - 13, c.X + 14, c.Y + 14})
	if err != nil {
		return false
	}
	type transfer struct {
		p              *link
		v              *player
		before         game.Recipient
		old            player
		packet, notice string
		events         string
	}
	var group []*transfer
	members := map[*link]bool{}
	add := func(q *link, v *player) bool {
		if members[q] || v.walk.battle && (battle == (battleHandle{}) || v.battle != battle) || v.walk.busy {
			return false
		}
		members[q] = true
		group = append(group, &transfer{p: q, v: v, before: q.recipient, old: *v})
		return true
	}
	if !add(p, leader) {
		return false
	}
	followers := leader.walk.members[:]
	if !party {
		followers = nil
	}
	for _, id := range followers {
		if id == (session.ID{}) {
			continue
		}
		q := s.links[id.Slot]
		v := s.observer(q)
		if v == nil || q.entry.ID != id || !v.walk.follower || q.recipient.Scene != p.recipient.Scene || !add(q, v) {
			return false
		}
	}
	if party && len(group) == 1 {
		for current := leader; ; {
			q, linked := s.followPeer(current.companion)
			if linked == nil || members[q] {
				break
			}
			if !add(q, linked) {
				return false
			}
			current = linked
		}
	}
	moved := 0
	defer func() {
		for _, t := range group[:moved] {
			t.v.login.State = t.old.login.State
			t.old.login = t.v.login
			*t.v = t.old
			t.p.recipient = t.before
			s.world.Objects.Move(t.v.presence.Object, cell(t.p))
		}
	}()
	for _, t := range group {
		v, q := t.v, t.p
		if !s.world.Objects.Move(v.presence.Object, c) {
			return false
		}
		moved++
		q.recipient.Scene = session.Scene{Map: c.Map, Floor: c.Floor, Generation: uint64(uint32(m.Sequence))}
		q.recipient.X, q.recipient.Y = c.X, c.Y
		a := &v.login.State
		a.MapID, a.Floor, a.X, a.Y = c.Map, c.Floor, c.X, c.Y
		v.petFrame, v.petDirection = -1, a.Dir
		v.walk.sequence++
		v.walk.commands = ""
		if !v.updateArea(s.cfg.data, to) {
			return false
		}
		rec, e := s.playerRecord(v)
		if e != nil {
			return false
		}
		t.events = v.parameterPacket(51, 0)
		if q == p && len(group) > 1 {
			t.events += v.parameterPacket(41, 1)
		}
		t.notice = textPacket("nsY", rec) + v.injuryPacket() + t.events
		t.packet = Numbers("OaHi", v.area.Values[:]...)
		pending := q.batch
		pending.Flush(func(raw []byte) bool {
			t.packet += string(raw)
			return true
		})
		t.packet += MapHeader(a, m, v.walk.sequence)
	}
	region := r.packet()
	for _, t := range group {
		visible, e := s.visiblePlayers(t.p.recipient)
		if e != nil {
			return false
		}
		t.packet += visible + t.notice
		for _, other := range group {
			if other != t {
				t.packet += other.events
			}
		}
		t.packet += region + t.v.effectPackets(s.cfg.data, to.Location, now)
		preview := t.p.stream
		if _, e = preview.Encode([]byte(t.packet), s.dict, false); e != nil {
			return false
		}
	}
	if commit != nil && !commit() {
		return false
	}
	moved = 0
	for _, t := range group {
		s.viewers(t.before, true, func(q *link, _ *player) {
			if !members[q] {
				s.sendSelection(q, []byte(Numbers("uSB", int32(t.v.presence.Object.Number()))))
			}
		})
	}
	for _, t := range group {
		q := t.p
		q.entry.ChangeScene(q.recipient.Scene)
		t.v.targets = nil
		t.v.targetItem = nil
		t.v.profileCard = nil
		t.v.shovel = nil
		t.v.dialogue = npcDialogue{}
		s.cancelTrade(q.entry.ID, t.v)
		s.releaseStall(t.v)
		q.batch = protocol.Batch{}
		s.sendSelection(q, []byte(t.packet))
		s.viewers(q.recipient, false, func(other *link, _ *player) {
			if !members[other] {
				s.sendSelection(other, []byte(t.notice))
			}
		})
		s.cfg.events.print("[传送] 会话 %d，地图 %d/%d，坐标 (%d,%d)", q.entry.ID.Serial, c.Map, c.Floor, c.X, c.Y)
		if s.saves.queue != nil && !s.saves.checkpoint(q.entry.ID) {
			s.cfg.events.print("[警告] 会话 %d，传送检查点保存请求失败", q.entry.ID.Serial)
			q.entry.Closing = true
		}
	}
	return true
}
