#include "muir.h"
float muir_relu(float x){ return x > 0.0f ? x : 0.0f; }
int muir_dense_ref(const float *in,size_t ni,const float *w,const float *b,size_t no,float *out){
 if(!in||!w||!b||!out||!ni||!no) return -1;
 for(size_t j=0;j<no;j++){ float a=b[j]; for(size_t i=0;i<ni;i++) a += in[i]*w[i*no+j]; out[j]=a; }
 return 0;
}
