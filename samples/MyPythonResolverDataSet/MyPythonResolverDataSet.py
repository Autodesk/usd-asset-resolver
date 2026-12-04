import sys

from pxr import Ar
import AdskUsdAssetResolver


def mon_legume() -> str:
    return "patate"


AdskUsdAssetResolver.ContextDataRegistry.RegisterContextData("MyPythonResolverDataSet") \
    .AddDynamicToken("legume", mon_legume) \
    .AddSearchPath("C:/tmp" if sys.platform == "win32" else "/tmp") \
    .AddStaticToken("fruit", "banane")
    
# Setting up a fully dynamic 3ds Max token
# The dynamic token class needs the `Evaluate` method to be defined minimally.
# In the sample, the constructor/destructor are used to set the 3ds Max
# time change callback to send `ChangeNotification` to the token evaluator
# in order for the context data to be reconstructed with the updated token value.
#
# from pymxs import runtime as rt
# import AdskUsdAssetResolver
# class myDynamicFrameToken(AdskUsdAssetResolver.TokenValueEvaluator):
#     def __init__(self, *args, **kwargs):
#         super(myDynamicFrameToken, self).__init__(*args, **kwargs)
#         rt.registerTimeCallback(self.TimeChange)
#     def __del__(self):
#         rt.unregisterTimeCallback(self.TimeChange)
#     def Evaluate(self) -> str:
#         return str(int(rt.currentTime.frame))
#     def TimeChange(self):
#         self.ChangeNotification()
