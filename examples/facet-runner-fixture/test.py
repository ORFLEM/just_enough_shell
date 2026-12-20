"""Run real Facet interpreter/callback round trips on synthetic content only."""
import json
import pathlib
import subprocess
import sys

runner = sys.argv[1]
source = pathlib.Path(__file__).with_name("entry.facet").read_text()
req = dict(source=source, view="Panel", width=340, height=240, pad=6, gap=4,
           font=14, state=dict(count=1, history=["one", "two"]), settings={})

def run(values, ok=True):
    p = subprocess.run([runner], input=json.dumps(values), text=True, capture_output=True, timeout=5)
    assert (p.returncode == 0) == ok, (p.returncode, p.stderr)
    return json.loads(p.stdout) if ok else None

tree = run(req)
assert tree["actions"] == []
children = tree["nodes"][0]["children"]
assert [n["type"] for n in children] == [
    "JES.spectralium.Text", "JES.dycon.Icon", "JES.spectralium.Scroll",
    "JES.spectralium.Input", "JES.spectralium.Button",
]
assert children[0]["props"]["text"] == "Counter: 1"
assert len(children[2]["children"]) == 2
assert run(dict(req,event=dict(id=children[4]["events"]["on_click"], args=[])))["actions"] == [
    dict(name="increment", payload=dict(by=1))]
assert run(dict(req,event=dict(id=children[3]["events"]["on_submit"], args=["привет"])))["actions"] == [
    dict(name="submit", payload=dict(value="привет"))]
assert (
    run(dict(req,state=dict(count=2, history=[])))["nodes"][0]["children"][3]["props"]["reset"] == 2
)
run(dict(req,event=dict(id=90,args=[])), ok=False)
run(dict(req,source="view incomplete("), ok=False)
run(dict(req,source=source.replace('"Counter: " + state.count','actions.call("increment", {})')), ok=False)
run(dict(req,source='view Panel() { Rectangle(width: 30, height: 20) }'), ok=False)
print("FACET_WORKER_TREE_ACTIONS_REJECTIONS_PASS")
