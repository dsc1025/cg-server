package app

import (
	"bytes"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/session"
	"strconv"
	"time"
)

type outcome uint8

const (
	unmatched outcome = iota
	handled
	failed
)

type request struct {
	raw    string
	fields []string
	entry  *session.Entry
	now    time.Time
}
type handler func(request) (outcome, []byte)
type router struct {
	handlers        map[string]handler
	onlineElsewhere func(*session.Entry) bool
}

func candidates(op string) []string {
	switch op {
	case "xD":
		return []string{"watch_window", "party_window", "guild_window", "shovel_window", "profile_window", "npc_window", "bank_window"}
	case "pg":
		return []string{"warp_event", "house_event"}
	case "rh":
		return []string{"bank_page"}
	case "LaR":
		return []string{"profile_query"}
	case "kza":
		return []string{"profile_query"}
	case "Ak":
		return []string{"item_activation"}
	case "iVfo":
		return []string{"item_use"}
	case "IPy":
		return []string{"client_timing"}
	case "sM":
		return []string{"skill"}
	case "dcMv":
		return []string{"client_flags"}
	case "QeuC":
		return []string{"trade_targets"}
	case "aiAb":
		return []string{"trade_targets"}
	case "suI":
		return []string{"trade_targets"}
	case "OU":
		return []string{"trade_targets"}
	case "ixH":
		return []string{"trade_targets"}
	case "Cpa":
		return []string{"pet_equipment"}
	case "LKQy":
		return []string{"pet_states"}
	case "Ukuy":
		return []string{"pet_swap"}
	case "FvWm":
		return []string{"pet_drop"}
	case "QpfE":
		return []string{"item_drop"}
	case "woz":
		return []string{"gold_drop"}
	case "zA":
		return []string{"walk"}
	case "fIM":
		return []string{"pickup"}
	case "HJQp":
		return []string{"pet_skill_order"}
	case "Noeb":
		return []string{"skill_order"}
	case "MIS":
		return []string{"character_parameter"}
	case "klF":
		return []string{"character_parameter"}
	case "ih":
		return []string{"position"}
	case "ACwB":
		return []string{"own_title"}
	case "zGp":
		return []string{"title"}
	case "tj":
		return []string{"title"}
	case "ycX":
		return []string{"pet_name"}
	case "IHw":
		return []string{"growth"}
	case "kjSK":
		return []string{"growth"}
	case "PGXE":
		return []string{"client_report"}
	case "DE":
		return []string{"client_clock"}
	case "aSEl":
		return []string{"creation"}
	case "eL":
		return []string{"battle_command"}
	case "NgMy":
		return []string{"battle_command"}
	case "Rg":
		return []string{"battle_command"}
	case "ik":
		return []string{"watch_start"}
	case "IMv":
		return []string{"watch_start"}
	case "zn":
		return []string{"party"}
	case "JMh":
		return []string{"stall_end"}
	case "ylGN":
		return []string{"stall_start"}
	case "ElVN":
		return []string{"stall_browse"}
	case "wAo":
		return []string{"stall_purchase"}
	case "PfqV":
		return []string{"pet_mail"}
	case "rMsv":
		return []string{"pet_mail"}
	case "FPkR":
		return []string{"addressbook_remove"}
	case "vcAz":
		return []string{"addressbook_exchange"}
	case "uId":
		return []string{"mail"}
	case "CV":
		return []string{"mail"}
	case "fS":
		return []string{"recipe_list"}
	case "CZ":
		return []string{"guild_roster"}
	case "dbQC":
		return []string{"guild_remove"}
	case "XIsR":
		return []string{"guild_leave"}
	case "nkda":
		return []string{"guild_dissolution"}
	case "npzi":
		return []string{"guild_invite"}
	case "uHb":
		return []string{"guild_member_title"}
	case "GY":
		return []string{"guild_title"}
	case "Ufm":
		return []string{"guild_metadata"}
	case "GH":
		return []string{"profile_mail"}
	case "wD":
		return []string{"profile_contact_remove"}
	case "lz":
		return []string{"profile_visibility"}
	case "Ot":
		return []string{"profile_update"}
	case "HoW":
		return []string{"profile_categories"}
	case "TLKH":
		return []string{"profile_detail"}
	case "BG":
		return []string{"item_stamp"}
	case "lO":
		return []string{"login_gate"}
	case "uSr":
		return []string{"chat"}
	case "yi":
		return []string{"inventory"}
	case "HKSet", "HKGet", "HKSwap":
		return []string{"shortcut"}
	case "SWITM":
		return []string{"inventory"}
	case "SWITMP":
		return []string{"inventory"}
	case "SWITMP2":
		return []string{"inventory"}
	case "SWITMM":
		return []string{"inventory"}
	case "iET":
		return []string{"item_targets"}
	case "McVa":
		return []string{"item_targets"}
	case "as":
		return []string{"item_targets"}
	case "mjCv":
		return []string{"item_targets"}
	case "UUN":
		return []string{"map"}
	}
	return nil
}
func (r router) route(e *session.Entry, owner character.Key, line []byte, now time.Time) (outcome, []byte) {
	return r.routeAt(e, owner, line, now, now)
}
func (r router) routeAt(e *session.Entry, owner character.Key, line []byte, wall, now time.Time) (outcome, []byte) {
	if e == nil || e.Closing || e.Upstream || e.Phase() == session.Closed || e.Phase() == session.Saving {
		return failed, nil
	}
	if bytes.Equal(line, []byte("\n")) || bytes.Equal(line, []byte("\r\n")) {
		return handled, nil
	}
	f := protocol.Fields(string(line), false)
	op := protocol.Field(f, 0)
	if e.Phase() == session.Online && !e.Owns(owner) {
		return failed, nil
	}
	if (op == "PGXE" || op == "WA" || op == "DE" || op == "UUN") && len(line) > len(op) && line[len(op)] == 0x17 {
		return unmatched, nil
	}
	if op == "DE" || op == "PGXE" {
		now = wall
	}
	req := request{string(line), f, e, now}
	chain := candidates(op)
	if op == "WA" {
		chain = []string{"logout"}
	}
	if len(chain) > 0 {
		switch op {
		case "PGXE", "DE", "WA", "IPy", "aSEl":
		default:
			if e.Phase() != session.Online {
				return handled, nil
			}
		}
		if op == "xD" {
			if len(f) < 6 {
				return failed, nil
			}
			seq, button := protocol.Integer(f[3]), protocol.Integer(f[5])
			if seq >= 333 && seq <= 335 {
				for len(f) > 6 && f[len(f)-1] == "" {
					f = f[:len(f)-1]
				}
				if protocol.Field(f, 6) != strconv.FormatUint(e.ShopSerial(), 10) ||
					(button == 0 && len(f) != 8) || (button != 0 && len(f) != 7) {
					return handled, nil
				}
				req.fields = f
			}
			if !e.Confirm(protocol.Integer(f[4]), seq, button) {
				return handled, nil
			}
		}
		for _, name := range chain {
			if h := r.handlers[name]; h != nil {
				if status, b := h(req); status != unmatched {
					return status, b
				}
			}
		}
		return failed, nil
	}
	switch op {
	case "", "yp", "rvb", "IcE", "SWITMM", "cZt", "sz", "cEj", "nB", "FVm", "RXr", "Flvp":
		return handled, nil
	case "Or":
		return handled, protocol.Echo(protocol.Field(f, 1))
	case "JFVf":
		if e.Busy {
			return handled, []byte("whV 9 busy \n")
		}
		if e.Phase() != session.Connected {
			return handled, nil
		}
		if h := r.handlers["authenticate"]; h != nil {
			return h(req)
		}
		return handled, []byte("whV 9 faild \n")
	case "Xoee":
		if e.Phase() == session.Selecting {
			return handled, []byte("ed 5 \n")
		}
		return handled, nil
	case "Gp", "emRV", "Godf":
		switch e.Phase() {
		case session.Connected:
			return handled, nil
		case session.Selecting:
			if op == "Godf" && r.handlers["delete"] != nil {
				return r.handlers["delete"](req)
			}
			if op == "Gp" && r.handlers["list"] != nil {
				return r.handlers["list"](req)
			}
			if op == "emRV" && r.onlineElsewhere != nil && r.onlineElsewhere(e) {
				return handled, []byte("hPUd failed locked \n")
			}
			if op == "emRV" && r.handlers["select"] != nil {
				return r.handlers["select"](req)
			}
			return failed, nil
		}
		message, code := "Already Logged in\n", "1"
		if e.Phase() == session.Authenticating {
			message, code = "authorization required\n", "2"
		}
		prefix := "Daj " + code
		if op == "emRV" {
			prefix = "hPUd failed"
		} else if op == "Godf" {
			prefix = "oy failed"
		}
		return handled, []byte(prefix + " " + protocol.Escape(message) + " \n")
	case "RegisterInfo", "RegisterAccount":
		return failed, nil
	}
	return unmatched, nil
}
