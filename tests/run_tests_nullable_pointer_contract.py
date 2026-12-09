#!/usr/bin/env python3
"""Independently authored borrowed pointer return contract checks."""
import argparse,copy,json,subprocess,tempfile
from pathlib import Path
repo=Path(__file__).resolve().parent.parent
parser=argparse.ArgumentParser();parser.add_argument('--koichiro',default=str(repo/'koichiro'))
binary=str(Path(parser.parse_args().koichiro).resolve());fixture=repo/'tests/c/t282_nullable_pointer_contract.c';count=0
with tempfile.TemporaryDirectory(prefix='nullable-contract-',dir=repo/'tmp') as directory:
    work=Path(directory)
    api=dict(schemaVersion=1,kind='contracts',id='return.api',version='1',functions=[dict(
        symbol='c:@F@view',effects=[],accesses=[],preservesProtocols=True,assumption='api.behavior',returnPointer={'argument':1,'nullable':True})])
    project=dict(schemaVersion=1,kind='project',id='return.test',sources=[str(fixture)],contracts=['api.json'],acceptedAssumptions=['api.behavior'],
        profiles={'main':{'memoryAccess':True}},checks=[dict(file=str(fixture),function='good',profile='main')])
    def run(name,status='conditional',code=None,model=None,config=None):
        global count
        model=copy.deepcopy(api if model is None else model);cfg=copy.deepcopy(project if config is None else config);cfg['checks'][0]['function']=name
        (work/'api.json').write_text(json.dumps(model));(work/'project.json').write_text(json.dumps(cfg))
        p=subprocess.run([binary,'--format=json','--safety='+str(work/'project.json')],capture_output=True,text=True);r=json.loads(p.stdout)
        expected=1 if code=='UNACCEPTED_ASSUMPTION' else 2 if code=='SAFETY_INPUT_ERROR' else 0 if status in ['conditional','verified'] else 1
        assert p.returncode==expected and r['status']==status,(name,p.returncode,r,p.stderr)
        if code: assert code in {f['code'] for f in r['findings']},r
        if status=='conditional': assert 'api.behavior' in r['obligations'][0]['assumptions'],r
        count+=1;print('PASS',name,status,code or '');return r
    for name in ['guarded','equal','unequal','copied','called','relayed']: run(name)
    for name in ['unguarded','null_branch','stale_guard']: run(name,'violation','NULL_POINTER_ACCESS')
    run('guarded_bad','violation','SOURCE_ACCESS_RANGE')
    run('escaped','violation','EXPIRED_BORROW_ORIGIN')
    model=copy.deepcopy(api);model['functions'][0]['returnPointer']['nullable']=False
    run('unguarded',model=model)
    for value in [None,0,1,'true',[],{}]:
        model=copy.deepcopy(api);model['functions'][0]['returnPointer']['nullable']=value
        run('guarded','unverified','SAFETY_INPUT_ERROR',model)
    for symbol,name in [('visible','visible_caller'),('always_null','always_caller')]:
        model=copy.deepcopy(api);model['functions'][0]['symbol']='c:@F@'+symbol;model['functions'][0].pop('accesses')
        run(name,'verified',model=model)
        model['functions'][0]['returnPointer']['nullable']=False
        run(name,'violation','POINTER_RETURN_CONTRACT_MISMATCH',model)
    model=copy.deepcopy(api);model['functions'][0]['symbol']='c:@F@wrong';model['functions'][0].pop('accesses')
    run('wrong_caller','violation','POINTER_RETURN_CONTRACT_MISMATCH',model)
    model=copy.deepcopy(api);model['functions'][0]['returnPointer']['byteOffset']=1
    run('guarded','violation','SOURCE_ACCESS_RANGE',model)
    cfg=copy.deepcopy(project);cfg['acceptedAssumptions']=[]
    run('guarded','conditional','UNACCEPTED_ASSUMPTION',config=cfg)
    entry=work/'entry.c';helper=work/'helper.c'
    entry.write_text('extern char*helper(char*);int good(void){char a[8];char*p=helper(a);if(!p)return 0;return p[7];}')
    helper.write_text('extern char*view(char*);char*helper(char*p){return view(p);}')
    cfg=copy.deepcopy(project);cfg['sources']=[str(entry),str(helper)];cfg['checks'][0]['file']=str(entry)
    run('good',config=cfg)
    entry.write_text('extern char*helper(char*);int good(void){char a[8];char*p=helper(a);return p[7];}')
    run('good','violation','NULL_POINTER_ACCESS',config=cfg)
    model=copy.deepcopy(api)
    for name in ['start','finish']: model['functions'].append(dict(symbol='c:@F@'+name,effects=[],accesses=[],assumption='api.behavior'))
    spec=dict(schemaVersion=1,kind='protocols',id='return.spec',version='1',machines=[dict(id='transfer',states=['ready','busy'],initial='ready',terminal=['ready'],operations=[
        dict(symbol='c:@F@start',argument=1,**{'from':['ready'],'to':'busy'},borrow=dict(argument=2,mode='write')),
        dict(symbol='c:@F@finish',argument=1,**{'from':['busy'],'to':'ready'},releaseBorrow=True)])])
    (work/'spec.json').write_text(json.dumps(spec));cfg=copy.deepcopy(project);cfg['protocols']=['spec.json'];cfg['profiles']['main']['protocols']=['transfer']
    run('loan_conflict','violation','BORROW_ACCESS_CONFLICT',model,cfg)
    run('loan_good',model=model,config=cfg)
    run('loan_leak','violation','BORROW_NOT_ENDED',model,cfg)
print(f'{count} nullable-pointer-contract CLI checks passed')
