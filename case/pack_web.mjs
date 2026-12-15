import {NodeIO} from '@gltf-transform/core'
import {ALL_EXTENSIONS} from '@gltf-transform/extensions'
import {dedup,weld,simplify,meshopt,prune} from '@gltf-transform/functions'
import {MeshoptEncoder,MeshoptSimplifier} from 'meshoptimizer'
await Promise.all([MeshoptEncoder.ready,MeshoptSimplifier.ready])
const io=new NodeIO().registerExtensions(ALL_EXTENSIONS).registerDependencies({'meshopt.encoder':MeshoptEncoder})
const doc=await io.read(process.argv[2])
await doc.transform(dedup(),weld(),simplify({simplifier:MeshoptSimplifier,ratio:.38,error:.00048}),prune(),meshopt({encoder:MeshoptEncoder,level:'high',quantizePosition:16}))
await io.write(process.argv[2],doc)
