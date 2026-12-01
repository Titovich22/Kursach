"""Run against a fresh local server; no third-party Python packages."""
import json, urllib.request, urllib.error, sys
base='http://127.0.0.1:'+ (sys.argv[1] if len(sys.argv)>1 else '8080'); api='/api/v1.1'
keys=['operating_inflows','operating_outflows','investing_inflows','investing_outflows','opening_balance']
body=dict(zip(keys,[500000,300000,200000,100000,50000]))
calc=api+'/works/calc-individual'; hist=api+'/works/history-individual'; tests=api+'/admin/run-tests-individual'
def req(path, method='GET', data=None, token=None):
    h={'Content-Type':'application/json'}
    if token: h['Authorization']='Bearer '+token
    r=urllib.request.Request(base+path,data=None if data is None else json.dumps(data).encode(),headers=h,method=method)
    try:
        with urllib.request.urlopen(r,timeout=5) as f:return f.status,json.load(f)
    except urllib.error.HTTPError as e:return e.code,json.load(e)
def check(name, actual, expect):
    if actual!=expect: raise AssertionError(f'{name}: {actual!r} != {expect!r}')
    print(f'PASS | {name} | {actual}')
def login(name):
    s,d=req(api+'/auth/login','POST',{'username':name,'password':name});check('login '+name,s,200);return d['token']
check('health',req('/health')[0],200)
check('guest calc',req(calc,'POST',body)[0],401)
check('guest tests',req(tests)[0],401)
check('bad password',req(api+'/auth/login','POST',{'username':'user1','password':'admin1'})[0],401)
u=login('user1'); a=login('admin1'); o=login('owner1')
check('user tests denied',req(tests,token=u)[0],403)
status,result=req(calc,'POST',body,u);check('valid calculation',status,200)
check('net cash flow',result['net_cash_flow'],'Чистый денежный поток: 300000.00')
check('closing balance',result['closing_balance'],'Сальдо на конец периода: 350000.00')
check('ratio',result['sufficiency_ratio'],'Коэффициент достаточности: 1.75')
_, before=req(hist,token=u);check('history contains result',before[0]['result'],result)
check('invalid data rejected',req(calc,'POST',dict(body,operating_inflows=-1),u)[0],400)
check('invalid result not stored',req(hist,token=u)[1],before)
check('admin history isolated',req(hist,token=a)[1],[])
status,res=req(tests,token=a);check('admin tests',status,200);check('admin suite passed',res['passed'],20)
check('owner tests',req(tests,token=o)[0],200)
check('logout',req(api+'/auth/logout','POST',token=u)[0],200)
check('revoked token',req(hist,token=u)[0],401)
check('unknown route',req('/missing')[0],404)
print('22/22 checks passed')
