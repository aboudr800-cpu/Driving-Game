# last step: the leg fit of legs.py, and the left hand's fingers as the mirror image of the right one's (wheels are symmetrical)
import json,sys;f=sys.argv[1];d=json.load(open(f));L=json.load(open('legs.json'));m=lambda l:[[x,-y,-z,w] for x,y,z,w in l]
for c in d:
    d[c]['legs']=L[c];d[c]['fingers'][0]=m(d[c]['fingers'][1])
    if 'reach' in d[c]:d[c]['reach'][0]=[m(k) for k in d[c]['reach'][1]]
json.dump(d,open(f,'w'),separators=(',',':'))
