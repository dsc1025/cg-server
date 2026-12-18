package app

import (
	"context"
	"errors"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/storage"
	"strings"
	"unicode/utf8"
)

type loginIdentity struct {
	account, cdkey, clientInfo, authInfo string
	kind                                 int
}

func loginText(s string, limit int) string {
	if len(s) <= limit {
		return s
	}
	for limit > 0 && !utf8.RuneStart(s[limit]) {
		limit--
	}
	return s[:limit]
}
func loginToken(s string, limit int) string {
	first, _, _ := strings.Cut(strings.TrimLeft(s, " "), " ")
	return loginText(first, limit)
}
func loginFields(fields []string) (loginIdentity, string) {
	get := func(i int) string { return protocol.Unescape(protocol.Field(fields, i)) }
	account, info := get(1), get(4)
	id := loginIdentity{account: loginToken(account, 41), cdkey: loginToken(get(3), 31), authInfo: loginText(info, 127)}
	if info == "1.0-3.7" {
		id.kind = 1
	} else {
		id.clientInfo = loginText(info, 41)
		if account == "9a5df018ea7decf81da8956efabf6893" {
			id.kind = 2
		}
	}
	return id, loginToken(get(2), 15)
}

type authenticateUser func(context.Context, string, string, string, int32) error

func (s *server) authentication(check authenticateUser) handler {
	return func(q request) (outcome, []byte) {
		e := q.entry
		p := s.links[e.ID.Slot]
		if p == nil || p.entry != e || s.table.Find(e.ID) != e || p.ip == "" {
			return failed, nil
		}
		if p.login.cdkey != "" {
			return handled, nil
		}
		login, pass := loginFields(q.fields)
		name := character.AccountID(login.cdkey)
		if !e.BeginAuth(name) {
			s.cfg.events.print("[登录] 会话 %d，当前状态不允许认证", e.ID.Serial)
			return handled, []byte("whV 3 faild \n")
		}
		p.login = login
		id, ip, limit := e.ID, p.ip, s.cfg.primary.Integer("loginnum", 5)
		var authErr error
		j := orderedJob{kind: jobAUTH, key: character.Key{Account: name}, ip: ip, work: func(ctx context.Context) error {
			authErr = check(ctx, login.cdkey, pass, ip, limit)
			return nil
		}, done: func(err error) {
			if err == nil {
				err = authErr
			}
			if s.links[id.Slot] != p || s.table.Find(id) != e || e.Closing {
				return
			}
			if err == nil && s.table.AccountInUse(e) {
				err = storage.AccountLocked{}
			}
			if !s.table.Authenticated(id, err == nil) {
				return
			}
			if err == nil {
				s.cfg.events.print("[登录] 会话 %d，认证成功", id.Serial)
			} else {
				p.login = loginIdentity{}
				s.cfg.events.print("[登录] 会话 %d，认证失败，%s", id.Serial, businessError(err))
			}
			reply := "whV 0  \n"
			if errors.Is(err, storage.ErrAccountVersion) {
				reply = "whV 1 faild \n"
			} else if err != nil {
				reply = "whV 3 faild \n"
			}
			packet, encodeErr := p.stream.Encode([]byte(reply), s.dict, err == nil)
			if encodeErr != nil || !p.peer.Queue(packet) {
				e.Closing = true
			}
		}}
		if s.saves == nil || s.saves.queue.submit(j) == nil {
			s.cfg.events.print("[登录] 会话 %d，认证任务未入队", id.Serial)
			p.login = loginIdentity{}
			s.table.Authenticated(id, false)
			return handled, []byte("hPUd failed authorization\\Srequired\\n \n")
		}
		return handled, nil
	}
}
