package app

import (
	"io"
	"os"
	"testing"
)

func TestOrder(t *testing.T) {
	t.Chdir(t.TempDir())
	for name, data := range map[string]string{"cgmsv.cf": "maxskillnum=22\ndebuglevel=12", "custom": "debuglevel=3\ndbquenum=1\nauthquenum=1\nmaxskillnum=1", "msg.yml": "3: ok"} {
		if e := os.WriteFile(name, []byte(data), 0600); e != nil {
			t.Fatal(e)
		}
	}
	calls := 0
	check := func(s settings, _ io.Writer) error {
		calls++
		if s.setup.Numbers["debuglevel"] != 5 || s.runtime.Rules.SkillSlots != 22 || s.messages[3] != "ok" {
			t.Fatal("precedence")
		}
		return nil
	}
	if e := run([]string{"cg", "-d5", "-fcustom"}, io.Discard, check); e != nil || calls != 1 {
		t.Fatal(e, calls)
	}
	if e := os.WriteFile("custom", []byte("dbquenum=1"), 0600); e != nil {
		t.Fatal(e)
	}
	if e := run([]string{"cg", "-fcustom"}, io.Discard, check); e == nil || calls != 1 {
		t.Fatal("missing queue")
	}
}
