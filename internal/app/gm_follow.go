package app

import (
	"fmt"
	"strings"
	"time"

	"github.com/dsc1025/cg-server/internal/session"
)

func (s *server) followPeer(ref partyCandidate) (*link, *player) {
	if ref == (partyCandidate{}) {
		return nil, nil
	}
	p := s.links[ref.id.Slot]
	v := s.observer(p)
	if v == nil || p.entry.ID != ref.id || v.presence.Object != ref.object {
		return nil, nil
	}
	return p, v
}

func (s *server) clearFollow(id session.ID, v *player) {
	if _, leader := s.followPeer(v.following); leader != nil && leader.companion.id == id {
		leader.companion = partyCandidate{}
	}
	if _, peer := s.followPeer(v.companion); peer != nil && peer.following.id == id {
		peer.following = partyCandidate{}
	}
	v.following, v.companion = partyCandidate{}, partyCandidate{}
}

func (c *gmCall) followChar() string {
	s, v := c.s, c.v
	if _, leader := s.followPeer(v.following); leader != nil {
		c.target += fmt.Sprintf(" unfollow=%d", leader.presence.Actor.Number())
		leader.companion, v.following = partyCandidate{}, partyCandidate{}
		return textPacket("Zd", fmt.Sprintf(s.cfg.messages[1857], leader.login.State.Name))
	}
	v.following = partyCandidate{}
	if c.args == "" {
		return c.fail("usage: [followchar account] or [followchar |name]")
	}
	key, facing := strings.CutPrefix(c.args, "|")
	p, reason := c.find(key, facing, !facing)
	if p == nil && facing && len(key) > 1 && strings.HasSuffix(key, "|") {
		p, reason = c.find(strings.TrimSuffix(key, "|"), true, false)
	}
	if p == nil {
		return c.fail(reason)
	}
	if p == c.p {
		return c.fail("cannot follow self")
	}
	leader := s.observer(p)
	if leader == nil {
		return c.fail("target unavailable")
	}
	if _, peer := s.followPeer(leader.companion); peer != nil {
		return c.fail("target already followed")
	}
	leader.companion = partyCandidate{id: c.p.entry.ID, object: v.presence.Object}
	v.following = partyCandidate{id: p.entry.ID, object: leader.presence.Object}
	c.target += fmt.Sprintf(" follow=%d", leader.presence.Actor.Number())
	return textPacket("Zd", fmt.Sprintf(s.cfg.messages[1850], leader.login.State.Name))
}

func (s *server) watchCompanion(v *player, h battleHandle, now time.Time) bool {
	p, peer := s.followPeer(v.companion)
	if peer == nil {
		return true
	}
	if peer.walk.battle {
		return false
	}
	watch, ok := s.watchBattle(p, h, now)
	if !ok {
		return false
	}
	if s.sendBattleModes(watch) {
		return true
	}
	s.releaseBattle(watch)
	return false
}
