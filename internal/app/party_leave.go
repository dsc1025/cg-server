package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/session"
	"slices"
)

func (s *server) partyAppearance(p *link, v *player) {
	if v.displaySlot < 0 || s.observer(p) != v {
		return
	}
	if !v.walk.follower && v.walk.members == [4]session.ID{} {
		v.petFrame, v.petDirection = -1, v.login.State.Dir
	}
	if record, err := s.playerRecord(v); err == nil {
		s.nearbyPacket(p.recipient, nil, textPacket("nsY", record))
	}
}

func (s *server) leaveParty(p *link, v *player) string {
	w := &v.walk
	left, sound := Numbers("bNY", 0, 1), Numbers("TFCu", 1)
	if !w.follower {
		if w.members == [4]session.ID{} {
			return ""
		}
		ids := w.members
		w.members = [4]session.ID{}
		packet := left + textPacket("Zd", s.cfg.messages[502]) + sound
		for _, id := range ids {
			if id == (session.ID{}) {
				continue
			}
			if m := s.saves.players[id]; m != nil {
				m.walk.follower = false
				if q := s.links[id.Slot]; s.observer(q) == m {
					s.sendSelection(q, []byte(packet))
					s.partyAppearance(q, m)
				}
			}
		}
		s.partyFlag(p, v, 0)
		s.partyAppearance(p, v)
		return packet
	}
	id := s.partyIDs(p, v)[0]
	w.follower = false
	l := s.saves.players[id]
	if l == nil {
		return left
	}
	i := slices.Index(l.walk.members[:], p.entry.ID)
	if i < 0 {
		return left
	}
	l.walk.members[i] = session.ID{}
	clearSlot := partyMember(i+1, nil)
	notify := textPacket("Zd", fmt.Sprintf(s.cfg.messages[503], v.login.State.Name)) + sound + clearSlot
	leader := s.links[id.Slot]
	if leader != nil && leader.entry.ID == id {
		prev, gap := cell(leader), cell(p)
		for _, peer := range s.partyPeers(leader, l) {
			if peer == nil || s.observer(peer) == nil {
				continue
			}
			s.sendSelection(peer, []byte(notify))
			if peer == leader || peer.recipient.Scene != leader.recipient.Scene {
				continue
			}
			c := cell(peer)
			if c.X-prev.X > 1 || prev.X-c.X > 1 || c.Y-prev.Y > 1 || prev.Y-c.Y > 1 {
				if d := toward(gap.X-c.X, gap.Y-c.Y); d >= 0 {
					s.stepPlayer(peer, s.saves.players[peer.entry.ID], d)
				}
				gap = c
			}
			prev = cell(peer)
		}
		if l.walk.members == [4]session.ID{} {
			s.partyFlag(leader, l, 0)
			s.partyAppearance(leader, l)
		}
	}
	s.partyAppearance(p, v)
	return textPacket("Zd", s.cfg.messages[504]) + sound + clearSlot + left
}
