"""Read-only comparison of Vigil's six fixed cameras with the Three.js captures.

Usage: python compare_views.py Saved/Proof/<hall-run> [--reference Saved/Proof/<earlier-run>]
Requires NumPy and OpenCV with SIFT. No images are created or overwritten.
"""
import argparse
from pathlib import Path

import cv2
import numpy as np

ANGLES = ('hall', 'apse', 'stone', 'dome', 'water', 'fire')
ORIGINAL = Path(__file__).resolve().parents[3] / 'Threejs' / 'work' / 'radiance' / 'viewportGPU'


def load(path):
    if not path.is_file():
        raise FileNotFoundError(str(path))
    array = cv2.imread(str(path), cv2.IMREAD_COLOR)
    if array is None:
        raise ValueError(f'Unreadable screenshot {path}')
    return array


def values(frame):
    h, w = frame.shape[:2]
    # Exclude the outermost 5% to reduce sensitivity to vignette differences.
    roi = frame[h//20:h*19//20,w//20:w*19//20]
    rgb = np.median(roi[::3,::3,::-1],axis=(0,1))
    y = cv2.cvtColor(roi,cv2.COLOR_BGR2GRAY)
    p = np.percentile(y,(5,50,95))
    return ('RGB %3d/%3d/%3d   Y5/50/95 %3d/%3d/%3d   dark %5.1f%%   white %4.1f%%'
            % (*rgb,*p,100*np.mean(y<=3),100*np.mean(y>=252)))


def patch_luminance(image, points):
    # Sample the same small patch at each matched feature. Linearize the
    # displayed sRGB values, with no inference about the engine's HDR exposure.
    h, w = image.shape[:2]
    x, y = np.round(points * (w/1920.,h/1080.)).astype(int).T
    dx,dy = np.mgrid[-3:4,-3:4].reshape(2,-1)
    samples = image[(y[:,None]+dy).clip(0,h-1),(x[:,None]+dx).clip(0,w-1),::-1]/255.
    linear = np.where(samples<=.04045,samples/12.92,((samples+.055)/1.055)**2.4)
    return np.median(linear @ (.2126,.7152,.0722),axis=1)


def landmarks(source, target):
    # Find stable stone and grille intersections across different light rigs.
    # The original also includes a crowd, so avoid pixel-difference thresholds.
    def features(image):
        mono = cv2.cvtColor(image,cv2.COLOR_BGR2GRAY)
        points, desc = detector.detectAndCompute(mono,None)
        locations = np.float32([k.pt for k in points])
        if len(points):
            locations *= (1920./mono.shape[1],1080./mono.shape[0])
        return locations, desc

    detector = cv2.SIFT_create(nfeatures=1800, contrastThreshold=.022)
    p, a = features(source)
    q, b = features(target)
    if a is None or b is None or len(a)<5 or len(b)<5:
        return 'insufficient features'
    matches = cv2.BFMatcher(cv2.NORM_L2).knnMatch(a,b,k=2)
    good = [first for first, second in matches if first.distance < .76*second.distance]
    if len(good)<5:
        return 'insufficient reliable matches'
    origin = np.float32([p[m.queryIdx] for m in good])
    observed = np.float32([q[m.trainIdx] for m in good])
    transform, inliers = cv2.estimateAffinePartial2D(origin,observed,method=cv2.RANSAC,
                                                    ransacReprojThreshold=4.5, maxIters=2000)
    if transform is None or inliers.sum()<5:
        return 'no consistent set of landmarks'
    scale = np.linalg.norm(transform[0,:2])
    offset = transform @ np.array((960.,540.,1.)) - np.array((960.,540.))
    keep = inliers[:,0]!=0
    error = np.linalg.norm((observed-origin)[keep],axis=1)
    summary = ('%d inliers, scale %.4f, centre (%+.1f,%+.1f), median displacement %.1f px at 1080p'
               % (inliers.sum(),scale,*offset,np.median(error)))
    old_y = patch_luminance(source,origin[keep])
    new_y = patch_luminance(target,observed[keep])
    mid = (old_y>.015) & (old_y<.6)
    if mid.sum()>=5:
        summary += f'\n  Matched midtone luminance {np.median(new_y[mid]/old_y[mid]):.2f} times reference'
    return summary


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('proof',type=Path,help='Folder with exactly six sequential gameplay PNGs')
    cli.add_argument('--reference',type=Path,default=ORIGINAL,
                     help='Original named camera images or six captures from a previous Unreal run')
    args = cli.parse_args()
    captures = sorted(args.proof.glob('*.png'))
    if len(captures)!=len(ANGLES):
        cli.error('Expected exactly six captures in hall, apse, stone, dome, water and fire order')
    reference = [args.reference/(angle+'.png') for angle in ANGLES]
    label = 'Three.js'
    if not all(p.is_file() for p in reference):
        reference = sorted(args.reference.glob('*.png'))
        label = 'Previous'
    if len(reference)!=len(ANGLES):
        cli.error('Expected six fixed cameras in '+str(args.reference))
    cv2.setNumThreads(1)
    for angle, original, capture in zip(ANGLES,reference,captures):
        source = load(original)
        target = load(capture)
        print(angle, capture.name)
        print('  '+label,values(source))
        print('  Unreal  ',values(target))
        print('  Geometry',landmarks(source,target))


if __name__ == '__main__':
    main()
