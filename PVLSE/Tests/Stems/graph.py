import numpy as np,onnxruntime as ort,sys
m=sys.argv[1];melt=m=='mel-roformer';p='weights/'+m+'/'+('mel-roformer.fp16.onnx' if melt else 'scnet.int8.onnx')
opt=ort.SessionOptions();opt.intra_op_num_threads=3;opt.inter_op_num_threads=1;opt.enable_cpu_mem_arena=False
s=ort.InferenceSession(p,sess_options=opt,providers=['CPUExecutionProvider'])
x=np.fromfile('spec.raw',dtype='float32').reshape(1,4,1025 if melt else 2049,801 if melt else 476)
s.run(None,{'mix_spec':x})[0].tofile('out.raw')
