#include "muir.h"
static void *muir_memcpy(void *dst,const void *src,size_t n){ unsigned char*d=dst; const unsigned char*s=src; while(n--)*d++=*s++; return dst; }
static float muir_absf(float x){return x<0.0f?-x:x;}
static int muir_finite(float x){return x==x && x<=3.402823466e38F && x>=-3.402823466e38F;}
static int take(const uint8_t **p,size_t *n,void *o,size_t z){ if(*n<z)return 0; muir_memcpy(o,*p,z); *p+=z; *n-=z; return 1; }
static int tid(uint8_t x){return x<MUIR_MAX_TENSORS;}
const char *muir_status_string(muir_status_t s){static const char* n[]={"OK","MAGIC","VERSION","TRUNCATED","OPCODE","TENSOR","SHAPE","NUMERIC","ASSERT","BUDGET"}; return (unsigned)s<10?n[s]:"?";}
muir_status_t muir_execute(muir_vm_t *v,const uint8_t *p,size_t n){
 uint32_t magic; uint16_t ver,flags; uint32_t psz; (void)flags;
 if(!v||!p||!take(&p,&n,&magic,4)||!take(&p,&n,&ver,2)||!take(&p,&n,&flags,2)||!take(&p,&n,&psz,4)) return MUIR_E_TRUNCATED;
 if(magic!=MUIR_MAGIC)return MUIR_E_MAGIC;
 if(ver!=MUIR_VERSION)return MUIR_E_VERSION;
 if(psz>n)return MUIR_E_TRUNCATED;
 n=psz; v->instructions=0;
 while(n){ if(++v->instructions>MUIR_MAX_INSTRUCTIONS)return MUIR_E_BUDGET; uint8_t op=*p++; n--;
  if(op==MUIR_OP_END)return MUIR_OK;
  if(op==MUIR_OP_INPUT||op==MUIR_OP_CONST){uint8_t d;uint16_t len;if(!take(&p,&n,&d,1)||!take(&p,&n,&len,2))return MUIR_E_TRUNCATED;if(!tid(d))return MUIR_E_TENSOR;if(!len||len>MUIR_MAX_ELEMENTS)return MUIR_E_SHAPE;size_t z=(size_t)len*4;if(n<z)return MUIR_E_TRUNCATED;v->tensors[d].length=len;muir_memcpy(v->tensors[d].data,p,z);p+=z;n-=z;continue;}
  if(op==MUIR_OP_DENSE){uint8_t d,x,w,b;uint16_t ni,no;if(!take(&p,&n,&d,1)||!take(&p,&n,&x,1)||!take(&p,&n,&w,1)||!take(&p,&n,&b,1)||!take(&p,&n,&ni,2)||!take(&p,&n,&no,2))return MUIR_E_TRUNCATED;if(!tid(d)||!tid(x)||!tid(w)||!tid(b))return MUIR_E_TENSOR;if(!ni||!no||no>MUIR_MAX_ELEMENTS||(size_t)ni*no>MUIR_MAX_ELEMENTS)return MUIR_E_SHAPE;if(v->tensors[x].length!=ni||v->tensors[w].length!=(size_t)ni*no||v->tensors[b].length!=no)return MUIR_E_SHAPE;v->tensors[d].length=no;if(muir_dense_ref(v->tensors[x].data,ni,v->tensors[w].data,v->tensors[b].data,no,v->tensors[d].data))return MUIR_E_NUMERIC;continue;}
  if(op==MUIR_OP_RELU){uint8_t d,x;if(!take(&p,&n,&d,1)||!take(&p,&n,&x,1))return MUIR_E_TRUNCATED;if(!tid(d)||!tid(x))return MUIR_E_TENSOR;v->tensors[d].length=v->tensors[x].length;for(unsigned i=0;i<v->tensors[x].length;i++)v->tensors[d].data[i]=muir_relu(v->tensors[x].data[i]);continue;}
  if(op==MUIR_OP_ADD){uint8_t d,a,b;if(!take(&p,&n,&d,1)||!take(&p,&n,&a,1)||!take(&p,&n,&b,1))return MUIR_E_TRUNCATED;if(!tid(d)||!tid(a)||!tid(b))return MUIR_E_TENSOR;if(v->tensors[a].length!=v->tensors[b].length)return MUIR_E_SHAPE;v->tensors[d].length=v->tensors[a].length;for(unsigned i=0;i<v->tensors[d].length;i++)v->tensors[d].data[i]=v->tensors[a].data[i]+v->tensors[b].data[i];continue;}
  if(op==MUIR_OP_ASSERT_CLOSE){uint8_t x;uint16_t len;float eps;if(!take(&p,&n,&x,1)||!take(&p,&n,&len,2)||!take(&p,&n,&eps,4))return MUIR_E_TRUNCATED;if(!tid(x))return MUIR_E_TENSOR;if(v->tensors[x].length!=len||len>MUIR_MAX_ELEMENTS)return MUIR_E_SHAPE;for(unsigned i=0;i<len;i++){float e;if(!take(&p,&n,&e,4))return MUIR_E_TRUNCATED;if(!muir_finite(v->tensors[x].data[i])||muir_absf(v->tensors[x].data[i]-e)>eps)return MUIR_E_ASSERT;}continue;}
  return MUIR_E_OPCODE;
 }
 return MUIR_E_TRUNCATED;
}
