package app

import (
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
	"github.com/dsc1025/cg-server/internal/session"
	"strings"
	"testing"
	"time"
)

func scriptFixture(t *testing.T) (*eventRun, func(string) string, func(int32, string) string) {
	t.Helper()
	s, v, _ := cardFixture(t, "")
	p := s.links[0]
	d := s.cfg.data
	d.NPCs = []resource.NPC{{Type: 8, Name: "士兵", Fields: [22]int32{6: 1, 7: 41, 8: 30, 9: 41, 10: 30, 17: 6, 18: 100, 20: 1}}}
	at := time.Unix(100, 0)
	if s.world.SpawnNPCs(at, false, game.NPCFactory{}) != 1 {
		t.Fatal("spawn")
	}
	h, _ := s.world.Objects.ByNumber(11)
	r := &eventRun{server: s, p: p, v: v, n: s.world.NPC(h), now: at}
	if r.n == nil {
		t.Fatal("event")
	}
	return r, func(source string) string {
			run := eventRun{server: s, p: p, v: v, n: r.n, now: at}
			return run.execute(&eventScript{lines: strings.Split(source, "\n")}, 0)
		}, func(button int32, arg string) string {
			return shopReply(t, s, p, 326, int32(h.Number()), button, arg)
		}
}

func TestNPCScript(t *testing.T) {
	r, run, reply := scriptFixture(t)
	calls := 0
	r.itemRoll = func(lo, hi int) int { calls++; return hi }
	r.v.login.State.Name = "旅人"
	out := run(`BLOCK Level<1 && Random10,0>0
EndWindow "wrong"
BLOCK Level==10 || Random10,0>0
IF Level+Gold==10 && Random10,1==9
GoSub A
Else
EndWindow "bad"
EndIf
GoToF end
$A$
GoSub B
Return
$B$
Window "Hello # @N",Yes,No # ignore
Window_Yes
LocalCount0 += 1
Return
Window_No
EndBlock
*end*
EndWindow "done"`)
	if calls != 1 || !strings.Contains(out, "Hello") || !strings.Contains(out, "旅人") || r.v.dialogue.script.depthCalls != 2 {
		t.Fatal(out, calls)
	}
	if got := reply(4, ""); !strings.Contains(got, "done") || r.v.vars.counts[0] != 1 || reply(4, "") != "" {
		t.Fatal(got)
	}
	for _, expr := range []string{"level=10", "level==", "random10==0", "localcount33==0", "level==10&gold>1", "gold==2147483648"} {
		if _, ok := r.condition(expr, true); ok {
			t.Fatal(expr)
		}
	}
}

func TestNPCNavigation(t *testing.T) {
	r, run, reply := scriptFixture(t)
	run(`block
Window "first",prev,next
LocalCount0+=1
Window "second",prev,next_2
next_2:
Window "third",select[2]_7,cancel
select[2]_7:
EndWindow "fourth"`)
	if !strings.Contains(reply(32, ""), "second") || !strings.Contains(reply(16, ""), "first") ||
		!strings.Contains(reply(32, ""), "second") || !strings.Contains(reply(32, ""), "third") ||
		!strings.Contains(reply(0, "2"), "fourth") || r.v.vars.counts[0] != 2 {
		t.Fatal("navigation", r.v.vars.counts)
	}
	run("block\nWindow 12345,OK")
	if reply(1, "") != "" {
		t.Fatal("missing message")
	}
	run("block\nWindow \"test\",OK,Cancel\nAddGold10")
	reply(2, "")
	if reply(1, "") != "" || r.v.login.State.Gold != 0 {
		t.Fatal("cancel")
	}
}

func TestNPCEventOwners(t *testing.T) {
	r, run, reply := scriptFixture(t)
	source := "block EndEvent31==0\nWindow \"reward\",Yes,No\nWindow_Yes\nEndEvent31=1\nAddGold5\nEndBlock"
	run(source)
	q := r.links[1]
	other := r.observer(q)
	other.login.State.X, q.recipient.X = 42, 42
	r.world.Objects.Move(other.presence.Object, cell(q))
	peer := eventRun{server: r.server, p: q, v: other, n: r.n, now: r.now}
	peer.execute(&eventScript{lines: strings.Split(source, "\n")}, 0)
	reply(4, "")
	reply(4, "")
	run(source)
	reply(4, "")
	if r.v.login.State.Gold != 5 || other.login.State.Gold != 0 || !q.entry.HasWindow(11, 326) {
		t.Fatal("isolation")
	}
	q.entry.ChangeScene(session.Scene{Floor: 2})
	shopReply(t, r.server, q, 326, 11, 4, "")
	if other.login.State.Gold != 0 {
		t.Fatal("scene")
	}
}

func TestHallTurn(t *testing.T) {
	r, _, reply := scriptFixture(t)
	t.Chdir("../..")
	r.n.Definition.Argument = "EVE_6039.txt"
	r.cfg.data.Messages = resource.Messages{12275: "传送"}
	r.v.walk.commands = "AC"
	r.advanceWalk(r.p, r.v, r.now)
	if r.p.entry.HasWindow(11, 326) {
		t.Fatal("wrong direction")
	}
	r.advanceWalk(r.p, r.v, r.now)
	if !r.p.entry.HasWindow(11, 326) || r.p.entry.Closing {
		t.Fatal("missing soldier dialogue")
	}
	reply(8, "")
	if r.p.entry.HasWindow(11, 326) {
		t.Fatal("declined")
	}
	c := frontCell(r.p, r.v)
	c.X++
	if !r.world.Objects.Move(r.n.Object, c) {
		t.Fatal("move soldier")
	}
	r.n.State.X = c.X
	r.n.State.Dir = 4
	r.v.walk.commands = "C"
	r.advanceWalk(r.p, r.v, r.now)
	if r.p.entry.HasWindow(11, 326) {
		t.Fatal("sideways soldier two cells away")
	}
	r.n.State.Dir = 6
	r.v.walk.commands = "C"
	r.advanceWalk(r.p, r.v, r.now)
	if !r.p.entry.HasWindow(11, 326) {
		t.Fatal("facing soldier two cells away")
	}
}

func TestHallTalk(t *testing.T) {
	r, run, reply := scriptFixture(t)
	t.Chdir("../..")
	r.v.login.State.Dir = 2
	run("block\nWindow \"old\",Yes,No\nWindow_Yes\nAddGold5")
	r.n.Definition.Argument = "missing_event.txt"
	r.talkNPC(r.p, r.v, "hi", 1, false, r.now)
	reply(4, "")
	if r.v.login.State.Gold != 0 || r.v.dialogue.script != nil {
		t.Fatal("stale dialogue")
	}
	r.n.Definition.Argument = "EVE_6039.txt"
	r.cfg.data.Messages = resource.Messages{12275: "传送"}
	if out := r.talkNPC(r.p, r.v, "hi", 1, false, r.now); !strings.Contains(out, "传送") {
		t.Fatal(out)
	}
	reply(8, "")
	if r.p.entry.HasWindow(11, 326) {
		t.Fatal("declined")
	}
	r.cfg.data.Maps[resource.Location{Floor: 11015}] = r.cfg.data.Maps[resource.Location{Floor: 1}]
	r.talkNPC(r.p, r.v, "hi", 1, false, r.now)
	reply(4, "")
	if c := cell(r.p); c.Floor != 11015 || c.X != 7 || c.Y != 8 {
		t.Fatal(c)
	}
}
