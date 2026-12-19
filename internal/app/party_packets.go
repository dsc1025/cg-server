package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/session"
	"slices"
	"strconv"
	"strings"
)

func partyMember(slot int, v *player) string {
	payload := "0|"
	if v != nil {
		a := &v.login.State
		payload = fmt.Sprintf("1|%d|%d|%d|%d|%d|%s|", v.presence.Object.Number(), a.Level, v.login.Status.Values[0], a.HP, a.ForcePoint, a.Name)
	}
	return textPacket("JJQj "+protocol.Number(int32(slot)), payload)
}

func (s *server) partyFlag(p *link, v *player, value int) {
	s.watchGround(p, v, 41)
	a := &v.login.State
	if a.OtherFlags&0x40 != 0 {
		return
	}
	r := fmt.Sprintf("%s|%d|%d|41|%d|%d", protocol.Number(int32(v.presence.Object.Number())), a.X, a.Y, a.Dir, value)
	s.viewers(p.recipient, false, func(q *link, _ *player) {
		if !q.batch.Motion(r) {
			q.entry.Closing = true
		}
	})
}

func (s *server) partyPeers(p *link, l *player) [5]*link {
	peers := [5]*link{p}
	for i, id := range l.walk.members {
		if id == (session.ID{}) {
			continue
		}
		q := s.links[id.Slot]
		if m := s.observer(q); m != nil && q.entry.ID == id && m.walk.follower {
			peers[i+1] = q
		}
	}
	return peers
}

func (s *server) joinParty(p *link, v *player, q *link, l *player) (string, bool) {
	if q == p || !acceptsParty(l) || v.walk.follower || v.walk.members != [4]session.ID{} {
		return "", false
	}
	slot := slices.Index(l.walk.members[:], session.ID{}) + 1
	created := l.walk.members == [4]session.ID{}
	if created {
		s.partyFlag(q, l, 1)
	}
	l.walk.members[slot-1] = p.entry.ID
	v.walk.follower = true
	v.walk.commands = ""
	if created {
		s.partyAppearance(q, l)
	}
	s.partyAppearance(p, v)
	peers := s.partyPeers(q, l)
	var roster, own strings.Builder
	for i, peer := range peers {
		if peer == nil {
			continue
		}
		m := s.saves.players[peer.entry.ID]
		a := &m.login.State
		own.WriteString(partyMember(i, m))
		fmt.Fprintf(&roster, "%s|%d|%d|%d|%d|", protocol.Number(int32(m.presence.Object.Number())), a.HP, m.login.Status.Values[0], a.ForcePoint, m.login.Status.Values[1])
	}
	all := textPacket("TNT", roster.String())
	for _, peer := range peers {
		if peer == nil || peer == p {
			continue
		}
		packet := ""
		if created && peer == q {
			packet = partyMember(0, l)
		}
		packet += partyMember(slot, v) + textPacket("Zd", fmt.Sprintf(s.cfg.messages[498], v.login.State.Name)) + Numbers("TFCu", 0) + all
		s.sendSelection(peer, []byte(packet))
	}
	return own.String() + textPacket("Zd", s.cfg.messages[499]) + Numbers("TFCu", 0) + all + Numbers("bNY", 1, 1), true
}

func (s *server) receiveParty(q request) (outcome, []byte) {
	n := func(i int) int32 { return protocol.Integer(protocol.Field(q.fields, i)) }
	window := protocol.Field(q.fields, 0) == "xD"
	if window && n(3) == 3 {
		return s.receiveAddressBook(q)
	}
	if window && n(3) != 4 {
		return unmatched, nil
	}
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry {
		return handled, nil
	}
	s.verifyWalk(p, v, n(1), n(2))
	if window {
		if n(4) != -1 || v.walk.battle || v.login.State.OtherFlags&0x40 != 0 {
			return handled, nil
		}
		index, _ := strconv.Atoi(protocol.Unescape(protocol.Field(q.fields, 6)))
		target, leader := s.selectParty(p, v, index)
		return s.finishPartyRequest(p, v, target, leader, 785)
	}
	switch n(3) {
	case 0:
		return handled, []byte(s.leaveParty(p, v))
	case 1:
		return s.requestPartyJoin(p, v)
	default:
		return handled, nil
	}
}

func (s *server) requestPartyJoin(p *link, v *player) (outcome, []byte) {
	var target *link
	var leader *player
	var msg int32
	if p.entry.HasWindow(-1, 4) {
		p.entry.CloseWindow()
	}
	if s.partyCandidates(p, v) {
		msg = 500
	}
	refs := v.walk.candidates
	if len(refs) > 1 {
		var names strings.Builder
		names.WriteString(s.cfg.messages[501])
		for _, ref := range refs {
			names.WriteString(s.saves.players[ref.id].login.State.Name + "\n")
		}
		if names.Len() > 1024 || !p.entry.OpenWindow(-1, 4, 2, 0) {
			return failed, nil
		}
		return handled, []byte(strings.TrimSuffix(Numbers("BZ", 2, 2, 4, -1), "\n") + protocol.Escape(names.String()) + " \n")
	}
	if len(refs) == 1 {
		target, leader = s.partyLeader(refs[0])
		v.walk.candidates = nil
	}
	return s.finishPartyRequest(p, v, target, leader, msg)
}

func (s *server) finishPartyRequest(p *link, v *player, target *link, leader *player, msg int32) (outcome, []byte) {
	if packet, ok := s.joinParty(p, v, target, leader); ok {
		return handled, []byte(packet)
	}
	packet := Numbers("bNY", 1, 0)
	if msg != 0 {
		packet = textPacket("Zd", s.cfg.messages[msg]) + packet
	}
	return handled, []byte(packet)
}
