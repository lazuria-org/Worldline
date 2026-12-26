"""Offline calibration. Never starts a server or updates the frozen observations."""
from copy import deepcopy
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest

from criteria import CATALOG, PROFILES, assess, assign, discover, verdict, PASS, FAIL, OPEN
from moments import HERE, CHEST, pairs, plans, selection, plan, render, reduce_case
from replay import PIN, coverage, evaluate, receipt, regression, replay, verify
from guide import publish, combined
import session
import modpair
from inventory import paired, shared_hashes
from archive import matches, read_cases, properties
from twins import digest

BINARY = Path(sys.argv.pop(1)).resolve()
SLOTS = Path(sys.argv.pop(1)).resolve()
FURNACE = PROFILES['electric-furnace-example']
SAMPLE = json.loads((HERE/'furnace.observations.json').read_text())

class CatalogTests(unittest.TestCase):
    def test_all_twelve_have_teeth(self):
        faults = dict(conservation=('ground',1),persistence=('restored',[0,0]),
            determinism=('runs',[1,2]),symmetry=('original','east'),temporality=('completions',2),
            boundaries=('edge',1),concurrency=('accepted',[2,1]),synchronization=('client',[0]),
            isolation=('neighbor_after',4),recovery=('recovered',[0,0]),stability=('samples',[0,33,0]),
            compatibility=('ab',2))
        self.assertEqual(len(CATALOG),12)
        self.assertEqual(faults.keys(),CATALOG.keys())
        self.assertEqual(assess(BINARY,FURNACE,SAMPLE),dict.fromkeys(faults,PASS))
        for rule,(key,wrong) in faults.items():
            with self.subTest(rule=rule):
                case = deepcopy(SAMPLE)
                case[rule][key] = wrong
                states = assess(BINARY,FURNACE,case)
                self.assertEqual(states,dict(dict.fromkeys(faults,PASS),**{rule:FAIL}))
                del case[rule][key]
                missing = assess(BINARY,FURNACE,case)
                self.assertEqual(missing[rule],OPEN)
                self.assertEqual(verdict(missing.values()),2)

    def test_contract_and_coverage(self):
        for rule,field,value in [('conservation','material','ore'),('conservation','before',False),
                                 ('persistence','operation','reopen'),('determinism','runs',[3]),
                                 ('compatibility','invariant','other'),('concurrency','accepted',[1]),
                                 ('stability','samples',[12]),('temporality','start',-1)]:
            case = deepcopy(SAMPLE)
            case[rule][field] = value
            self.assertEqual(assess(BINARY,FURNACE,case)[rule],OPEN)
        self.assertEqual(verdict([]),2)
        self.assertEqual(verdict([FAIL,OPEN]),1)
        for bad in [dict(capabilities=['inventry']),dict(FURNACE,delay=True)]:
            with self.assertRaises(ValueError):
                assign(bad)
        with self.assertRaises(ValueError):
            assess(BINARY,PROFILES['chest'],SAMPLE)
        self.assertEqual(assess(BINARY,dict(FURNACE,created=0),SAMPLE)['conservation'],FAIL)

    def test_four_way_intersection(self):
        index = dict(vanilla={'s','x'},a={'s','x'},b={'s'})
        self.assertEqual(paired(index,['a','b'])['common_inputs'],[])
        index['b+a'] = {'s','y'}
        self.assertEqual(paired(index,['a','b'])['common_inputs'],['s'])

    def test_archive_binds_both_script_and_trace(self):
        with TemporaryDirectory() as path:
            root = Path(path)
            script,sidecar,trace = [root/('demo.'+suffix) for suffix in ('script','sha256','trace')]
            script.write_bytes(b'first')
            original = b'client-trace 1\nscript '+digest(b'first').encode()+b'\nend 3\n'
            trace.write_bytes(original)
            expected = digest(original)
            sidecar.write_text(expected+'\n')
            self.assertTrue(matches(script,sidecar,trace,expected))
            script.write_bytes(b'changed')
            self.assertFalse(matches(script,sidecar,trace,expected))
            script.write_bytes(b'first')
            trace.write_bytes(original+b'extra')
            sidecar.write_text(digest(trace.read_bytes()))
            self.assertFalse(matches(script,sidecar,trace,expected))
            trace.write_bytes(original)
            self.assertFalse(matches(script,sidecar,trace,expected))

    def test_wrong_java_and_ambiguous_manifest(self):
        with TemporaryDirectory() as path:
            root = Path(path)
            (root/'PIN').write_text('jdk=temurin-21.0.12+8\n')
            with self.assertRaisesRegex(ValueError,'game JDK'):
                read_cases(root,'a'*64)
            with self.assertRaises(ValueError):
                properties(b'jdk=8\njdk=21')
            row = 'example '+'b'*64+'\n'
            (root/'traces.sha256').write_text(row)
            self.assertEqual(shared_hashes(root),{'example':'b'*64})
            (root/'traces.sha256').write_text(row+row)
            with self.assertRaises(ValueError):
                shared_hashes(root)

    def test_thirty_machine_fixture(self):
        with TemporaryDirectory() as path:
            root = Path(path)
            (root/'block-entities.tsv').write_text('class\tinventory\nBox\ttrue\nMotor\tfalse\n')
            (root/'blocks.tsv').write_text('mod\tid\tmeta\tkey\tblock_entity_class\n'+
                ''.join(f'example\t42\t{i}\tmachine{i}\tBox\n' for i in range(30)))
            items = discover(root,{'example:42:0':FURNACE})
            self.assertEqual(len(items),30)
            self.assertEqual(set(items['example:42:0']['criteria']),CATALOG.keys())
            for i in range(1,30):
                rules = items[f'example:42:{i}']['criteria']
                self.assertIn('compatibility',rules)
                self.assertIn('conservation',rules)
                self.assertNotIn('temporality',rules)
            with self.assertRaises(ValueError):
                discover(root,{'example:42:91':FURNACE})
            (root/'block-entities.tsv').write_text('class\tinventory\nBox\tunknown\n')
            with self.assertRaises(ValueError):
                discover(root,{})

class MomentTests(unittest.TestCase):
    def test_full_pairwise_and_seed(self):
        small,all_rows = plans(),selection(full=True)
        self.assertEqual((len(small),len(all_rows)),(9,54))
        self.assertEqual(len(set(map(render,all_rows))),54)
        every = lambda rows: set().union(*map(pairs,rows))
        self.assertEqual(every(small),every(all_rows))
        self.assertEqual(len(every(small)),45)
        self.assertEqual(len(selection(sample=7)),17)
        self.assertEqual(selection(sample=7,seed=13),selection(sample=7,seed=13))
        self.assertNotEqual(selection(sample=7,seed=1),selection(sample=7,seed=2))
        self.assertEqual(plan(selection(),['A','B'])['trials'],40)
        with self.assertRaises(ValueError):
            plan(small,['A','A'])
        with self.assertRaises(ValueError):
            selection(sample=45)
        with self.assertRaises(ValueError):
            render(dict(small[0],x=-1))

    def test_reduction_and_proposal(self):
        data,code = regression(BINARY)
        self.assertEqual(code,0)
        self.assertTrue(data['reduced_trigger_confirmed'])
        self.assertEqual(data['reduced_trigger'],CHEST['regressions'][0])
        self.assertNotEqual(data['trace'],data['reduced_trace'])
        with self.assertRaises(ValueError):
            reduce_case(plans()[0],lambda row:False)
        with TemporaryDirectory() as tmp:
            path = Path(tmp)/'proposal'
            publish(path,data)
            with self.assertRaises(FileExistsError):
                publish(path,{})
            self.assertEqual(json.loads(path.read_text()),data)

    def test_refuse_wrong_or_incomplete_evidence(self):
        for path,value in [(('identity','jar'),'unknown'),(('identity','mapped'),''),
                           (('cases',0,'script'),'wrong'),(('cases',0,'traces'),['a'*64]*3),
                           (('cases',0,'traces',1),'f'*64),(('cases',0,'observations'),[]),
                           (('cases',0,'observations',0,0,0),True)]:
            data = json.loads(PIN.read_text())
            node = data
            for k in path[:-1]:
                node = node[k]
            node[path[-1]] = value
            with self.assertRaises(ValueError):
                verify(data)
        data = json.loads(PIN.read_text())
        data['identity']['mapped'] = 'a'*64
        with self.assertRaises(ValueError):
            replay(BINARY,data)
        for traces in [[b'a']*3,[b'a']*3+[b'b'],[b'lockstep-trace 2\n']*4]:
            with self.assertRaises(ValueError):
                receipt(selection()[0],traces)

    def test_projection_cannot_certify_a_game(self):
        data = json.loads(PIN.read_text())
        result,code = coverage(data)
        self.assertEqual(code,2)
        self.assertEqual(result['criteria']['synchronization'],OPEN)
        self.assertEqual(result['criteria']['persistence'],OPEN)
        self.assertEqual(result['criteria']['concurrency'],PASS)
        data['cases'][1]['observations'][4][1][1] = 5
        self.assertEqual(coverage(data)[1],1)

    def test_candidate_and_authority(self):
        data = json.loads(PIN.read_text())
        del data['identity']
        for case in data['cases']:
            del case['traces']
        self.assertEqual(evaluate(BINARY,data)[1],0)
        # A different winner conserves the total and still diverges from the server.
        for point in data['cases'][1]['observations'][4:]:
            point.reverse()
        self.assertEqual(evaluate(BINARY,data)[1],1)
        data['cases'].pop()
        with self.assertRaises(ValueError):
            evaluate(BINARY,data)

class SessionTests(unittest.TestCase):
    def test_repeated_real_session(self):
        result,code = session.run_session(BINARY,SLOTS)
        self.assertEqual(code,0)
        self.assertEqual((result['ticks'],result['checkpoints'],result['positions']),(100,16,68))
        report,code = combined(BINARY,SLOTS)
        self.assertEqual(code,0)
        self.assertEqual(len(report['criteria']),9)
        self.assertEqual(report['lockstep'],{'boundaries':36,'concurrency':18,'determinism':54})

    def test_same_total_different_slot(self):
        observation = json.loads(session.PIN.read_text())['session']
        lines = observation['legs']['deposit']['client']
        lines[2] = lines[2].replace('4:8:0,-','-,4:8:0',1)
        result,code = session.judge_session(BINARY,SLOTS,session.receipt(observation,observation))
        self.assertEqual(code,1)
        self.assertEqual(result['criteria']['synchronization'],FAIL)
        self.assertEqual(result['criteria']['conservation'],PASS)

    def test_ground_neighbor_and_recovery(self):
        observation = json.loads(session.PIN.read_text())['session']
        rows = observation['legs']['deposit']['server']
        for i in range(1,len(rows)):
            rows[i]=rows[i].replace('1:3:0 -','1:2:0 -,4:1:0')
        restart = observation['legs']['interrupt']['server']
        restart[0] = restart[0].replace('4:8:0','4:7:0')
        result,code = session.judge_session(BINARY,SLOTS,session.receipt(observation,observation))
        self.assertEqual(code,1)
        for criterion in ('conservation','isolation','recovery','stability'):
            self.assertEqual(result['criteria'][criterion],FAIL)

    def test_absence_is_not_equivalence(self):
        proof = json.loads(session.PIN.read_text())
        del proof['runs'][1]
        with self.assertRaises(ValueError):
            session.verify_session(proof)
        bad = proof['session']['legs']['deposit']
        bad['client'].pop()
        with self.assertRaises(ValueError):
            session.records(bad,'deposit')
        with self.assertRaises(ValueError):
            session.stacks('4:0:0')
        with self.assertRaises(ValueError):
            session.receipt({},proof['session'])

    def test_recipe_conflict_and_missing_arm(self):
        example = json.loads((HERE/'recipe.evidence.json').read_text())
        self.assertEqual(modpair.conflict(example['arms']),FAIL)
        self.assertEqual(modpair.judge_pair()[1],1)
        self.assertEqual(modpair.judge_pair(calibrate=True)[1],0)
        example['arms']['ab'][1]['hot'][-1] = '-'
        self.assertEqual(modpair.conflict(example['arms']),OPEN)
        del example['arms']['b']
        self.assertEqual(modpair.conflict(example['arms']),OPEN)

    def test_projection_exercises_all_positions(self):
        for i in range(63):
            state = ['-']*68
            state[i]='4:9:0'
            state[66]='22:1:3'
            held = session.step(SLOTS,state,i)
            self.assertEqual(held[-1],'4:9:0')
            self.assertEqual(held[i],'-')
            self.assertEqual(session.step(SLOTS,held,i),state)
        right = session.step(SLOTS,state,62,'right')
        self.assertEqual((right[62],right[-1]),('4:4:0','4:5:0'))

if __name__=='__main__':
    unittest.main()
