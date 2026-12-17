import shlex,hashlib,subprocess,pathlib,concurrent.futures
def get(line):
 url,name,_,digest=shlex.split(line)
 for mirror in ['mirrors.aliyun.com','mirrors.tuna.tsinghua.edu.cn','archive.ubuntu.com']:
  if subprocess.call(['curl','-fsSL','--max-time','12','https://'+mirror+'/ubuntu/'+url.split('/ubuntu/')[1],'-o',name])==0 and hashlib.new(digest.split(':')[0].lower(),pathlib.Path(name).read_bytes()).hexdigest()==digest.split(':')[1]:return name
 raise Exception(name)
with concurrent.futures.ThreadPoolExecutor(6) as pool:
 for f in pool.map(get,open('list')):subprocess.run(['dpkg-deb','-x',f,'.'],check=True)
