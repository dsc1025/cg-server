package resource

import "testing"

func TestMessageTables(t *testing.T) {
	s := "0\tzero\n1\told\n1\t新\\n末\t3\n2\t\n2147483647\tbad"
	d := Data{Messages: parseMessages(s, false), BadMessages: parseMessages(s, true)}
	if len(d.Messages) != 2 || d.Messages[0] != "" || d.BadMessages[0] != "zero" || d.Messages[1] != "新\\n末" || len(parseMessages("", true)) != 0 {
		t.Fatal(d.Messages)
	}
	if v, ok := d.BadLine(1, 1, 4); !ok || v != "末" {
		t.Fatal(v)
	}
	if _, ok := d.BadLine(1, 1, 3); ok {
		t.Fatal("capacity")
	}
	if _, ok := d.BadLine(1, 2, 4); ok {
		t.Fatal("line")
	}
}
