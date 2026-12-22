class P extends AudioWorkletProcessor{
  constructor(o){super();
    const m=new WebAssembly.Module(o.processorOptions.wasm);
    this.x=new WebAssembly.Instance(m,{}).exports;this.x.init(sampleRate);this.last=-1;
    this.port.onmessage=e=>{const [f,...a]=e.data;this.x[f](...a)};
  }
  process(ins,outs){
    const ch=outs[0],n=ch[0].length,inp=ins[0]&&ins[0][0];
    this.x.live(inp?1:0);
    if(inp)new Float32Array(this.x.memory.buffer,this.x.input(),n).set(inp);
    const ptr=this.x.process(n);
    const b=new Float32Array(this.x.memory.buffer,ptr,n);
    for(const c of ch)c.set(b);
    const s=this.x.step()+8*this.x.running()+16*(this.x.scene()+1);if(s!==this.last){this.last=s;this.port.postMessage(s)}
    return true;
  }
}
registerProcessor('pulso8',P);
