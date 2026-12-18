package app

import (
	"context"
	"errors"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/session"
	"github.com/dsc1025/cg-server/internal/storage"
	"strings"
	"time"
)

type selectionStore interface {
	ListCharacters(context.Context, character.AccountID, string, int32) (storage.CharacterList, error)
	CreateCharacter(context.Context, character.AccountID, storage.Bundle, uint32) (int32, error)
}

func (s *server) sendSelection(p *link, reply []byte) {
	b, err := p.stream.Encode(reply, s.dict, false)
	if err != nil || !p.peer.Queue(b) {
		p.entry.Closing = true
	}
}
func (s *server) listPacket(list storage.CharacterList) ([]byte, error) {
	if list.Locked {
		return []byte("Daj 1 locked \n"), nil
	}
	job := func(id int32) (string, bool) {
		if s.cfg.data == nil || s.cfg.data.Skills == nil {
			return "", false
		}
		skills := s.cfg.data.Skills
		i, ok := skills.JobIndex[id]
		if !ok {
			return "", false
		}
		return skills.Jobs[i].Names[0], true
	}
	var text strings.Builder
	for _, entry := range list.Entries {
		record, err := entry.Record(job, nil)
		if err != nil {
			return nil, err
		}
		text.WriteString(loginText(record, 2047-text.Len()))
		if text.Len() == 2047 {
			break
		}
	}
	prefix := ""
	if trial := int32(int8(list.Trial)); trial != 0 {
		prefix = "PfM " + protocol.Number(trial) + " \n"
	}
	return []byte(prefix + "Daj 0 " + protocol.Escape(text.String()) + " \n"), nil
}
func (s *server) listCharacters(db selectionStore) handler {
	return func(q request) (outcome, []byte) {
		e, id := q.entry, q.entry.ID
		p := s.links[id.Slot]
		if p == nil || p.entry != e || !e.List() {
			return failed, nil
		}
		account, ip, limit := character.AccountID(p.login.cdkey), p.ip, s.cfg.primary.Integer("loginnum", 5)
		var list storage.CharacterList
		j := orderedJob{kind: jobLIST, key: character.Key{Account: account}, work: func(ctx context.Context) error {
			var err error
			list, err = db.ListCharacters(ctx, account, ip, limit)
			return err
		}, done: func(err error) {
			if s.table.Find(id) != e || s.links[id.Slot] != p || e.Closing || e.Phase() != session.Listing {
				return
			}
			if err != nil {
				s.cfg.events.print("[角色列表] 会话 %d，读取失败，%s", id.Serial, businessError(err))
				e.Closing = true
				return
			}
			reply, err := s.listPacket(list)
			if err != nil {
				e.Closing = true
				return
			}
			s.cfg.events.print("[角色列表] 会话 %d，角色 %d，锁定 %t", id.Serial, len(list.Entries), list.Locked)
			s.table.Listed(id)
			s.sendSelection(p, reply)
		}}
		if s.saves.queue.submit(j) == nil {
			s.table.Listed(id)
			return failed, nil
		}
		return handled, nil
	}
}
func creationResponse(ok bool, reg int32, message string) []byte {
	status := "successful"
	if !ok {
		status = "failed"
		reg = -1
	}
	return []byte("DZ " + status + " " + protocol.Number(reg) + " " + protocol.Escape(message) + " \n")
}
func (s *server) createCharacter(db selectionStore) handler {
	return func(q request) (outcome, []byte) {
		e, id := q.entry, q.entry.ID
		p := s.links[id.Slot]
		if p == nil || p.entry != e || p.login.cdkey == "" {
			return handled, nil
		}
		reject := func(message string) (outcome, []byte) {
			s.cfg.events.print("[创建角色] 会话 %d，请求未通过或任务未入队", id.Serial)
			return handled, creationResponse(false, -1, message)
		}
		switch e.Phase() {
		case session.Connected, session.Authenticating:
			return reject("authorization required\n")
		case session.Selecting:
		default:
			return reject("Not NOTLOGIN State\n")
		}
		var c character.Creation
		c.Name = protocol.Unescape(protocol.Field(q.fields, 2))
		c.Fields[0] = protocol.Integer(protocol.Field(q.fields, 1))
		for i := 1; i < len(c.Fields); i++ {
			c.Fields[i] = protocol.Integer(protocol.Field(q.fields, i+2))
		}
		now := q.now.Unix()
		if now < 0 || now > 1<<32-1 {
			return reject("create error\n")
		}
		account := character.AccountID(p.login.cdkey)
		b, err := s.prepareCreation(account, c, uint32(now), s.itemRoll)
		if err != nil {
			return reject(err.Error())
		}
		if !e.BeginCreate() {
			return reject("Not NOTLOGIN State\n")
		}
		var reg int32
		var createErr error
		j := orderedJob{kind: jobCREATE, key: character.Key{Account: account}, work: func(ctx context.Context) error {
			current := time.Now().Unix()
			if current < 0 || current > 1<<32-1 {
				return character.ErrCreation
			}
			reg, createErr = db.CreateCharacter(ctx, account, b, uint32(current))
			return nil
		}, done: func(err error) {
			if failure := errors.Join(err, createErr); failure == nil {
				s.cfg.events.print("[创建角色] 会话 %d，创建成功，角色编号 %d", id.Serial, reg)
			} else {
				s.cfg.events.print("[创建角色] 会话 %d，失败，%s", id.Serial, businessError(failure))
			}
			if s.table.Find(id) != e || s.links[id.Slot] != p || e.Closing || !s.table.Created(id) {
				return
			}
			message := ""
			if errors.Is(createErr, storage.ErrDuplicateName) {
				message = "DuplicateCharName"
			}
			s.sendSelection(p, creationResponse(err == nil && createErr == nil, reg, message))
		}}
		if s.saves.queue.submit(j) == nil {
			s.table.Created(id)
			return reject("create error\n")
		}
		return handled, nil
	}
}
